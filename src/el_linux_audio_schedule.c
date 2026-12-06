#define _DEFAULT_SOURCE

#include "el_system_audio.h"
#include "el_debug.h"
#include "el_system_sound.h"
#include "el_linux_sound.h"
#include "el_linux_snd.h"
#include "el_lib_async.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define VOICE_MAX 256
#define CLEAR_WAIT_US 1000
#define CLEAR_WAIT_MAX 200
#define WATCH_STEP_US 50000
#define WATCH_STEPS 10
#define PAUSE_WAIT_US 1000
#define PAUSE_WAIT_MAX 500
#define GAIN_ONE 65536
#define GAIN_WAIT_US 10000
#define GAIN_WAIT_STEPS 50

static struct el_sys_sound_chunk chunk;
static el_lib_async_atomic running;
static el_lib_async_atomic clear_request;
static el_lib_async_atomic64 now_frame;
static struct el_lib_async worker;
static struct el_lib_async watcher;
static el_lib_async_atomic watching;
static el_lib_async_atomic pause_request;
static el_lib_async_atomic paused;
static el_lib_async_atomic hw_active;
static void *hw_mixer;
static int hw_gain = -1;
static struct el_lib_async_mutex lock = EL_LIB_ASYNC_MUTEX_INIT;

static struct el_sys_audio_voice pending[VOICE_MAX];
static int pending_count;

static struct el_sys_audio_voice voices[VOICE_MAX];
static int voice_count;

static int32_t *mix;
static int16_t *out;
static float *apps;

static void take_pending(void)
{
    if (!el_lib_async_mutex_try(&lock))
    {
        return;
    }

    for (int i = 0; i < pending_count && voice_count < VOICE_MAX; i++)
    {
        voices[voice_count++] = pending[i];
    }
    pending_count = 0;

    el_lib_async_mutex_unlock(&lock);
}

static void voices_mix(int64_t now)
{
    for (int i = 0; i < voice_count; i++)
    {
        el_sys_audio_mix_voice(&voices[i], now, mix, chunk.period, chunk.channels);

        if (voices[i].pos >= voices[i].data->frames)
        {
            voices[i--] = voices[--voice_count];
        }
    }
}

static void buffers_free(void)
{
    free(mix);
    free(out);
    free(apps);
    mix = NULL;
    out = NULL;
    apps = NULL;
}

static int worker_run(void *arg)
{
    (void)arg;

    while (el_lib_async_atomic_get(&running))
    {
        if (el_lib_async_atomic_get(&pause_request))
        {
            el_lib_async_atomic_set(&paused, 1);
            usleep(PAUSE_WAIT_US);
            continue;
        }

        el_lib_async_atomic_set(&paused, 0);

        unsigned long n = chunk.period * chunk.channels;
        struct el_sys_audio_data data = {
            .samples = out,
            .frames = chunk.period,
            .channels = chunk.channels,
            .rate = chunk.rate,
        };
        int64_t now = el_lib_async_atomic64_get(&now_frame);

        if (el_lib_async_atomic_get(&clear_request))
        {
            voice_count = 0;
            el_lib_async_atomic_set(&clear_request, 0);
        }

        take_pending();

        memset(mix, 0, n * sizeof(int32_t));
        voices_mix(now);
        el_sys_audio_mix_float(mix, apps, el_linux_pipewire_read(apps, n));
        el_sys_audio_mix_clamp(mix, out, n);
        el_linux_pipewire_write(out, n);
        el_sys_audio_mix_gain(out, n, el_lib_async_atomic_get(&hw_active) ? GAIN_ONE : el_linux_pipewire_gain());

        el_sys_sound_write(&data);

        el_lib_async_atomic64_set(&now_frame, now + (int64_t)chunk.period);
    }

    return 0;
}

static int buffers_alloc(void)
{
    buffers_free();
    mix = calloc(chunk.period * chunk.channels, sizeof(int32_t));
    out = calloc(chunk.period * chunk.channels, sizeof(int16_t));
    apps = calloc(chunk.period * chunk.channels, sizeof(float));

    return !mix || !out || !apps;
}

static int worker_pause(void)
{
    el_lib_async_atomic_set(&pause_request, 1);

    for (int i = 0; i < PAUSE_WAIT_MAX; i++)
    {
        if (el_lib_async_atomic_get(&paused) || !el_lib_async_atomic_get(&running))
        {
            return 0;
        }

        usleep(PAUSE_WAIT_US);
    }

    el_lib_async_atomic_set(&pause_request, 0);

    return 1;
}

static void worker_resume(void)
{
    el_lib_async_atomic_set(&pause_request, 0);
}

static void mixer_sync(void)
{
    int gain;

    if (!hw_mixer)
    {
        return;
    }

    gain = el_linux_pipewire_gain();

    if (gain != hw_gain)
    {
        el_linux_snd_mixer_gain(hw_mixer, gain);
        hw_gain = gain;
    }
}

static void mixer_open(int gain)
{
    char card[32];

    if (hw_mixer || el_linux_sound_alsa_card(card, sizeof(card)) || el_linux_snd_mixer_open(&hw_mixer, card))
    {
        return;
    }

    hw_gain = -1;

    if (gain >= 0)
    {
        el_linux_snd_mixer_gain(hw_mixer, gain);
        hw_gain = gain;
    }
    else
    {
        mixer_sync();
    }

    el_lib_async_atomic_set(&hw_active, 1);
    debug_info("audio: hardware volume on %s", card);
}

static void mixer_close(void)
{
    if (!hw_mixer)
    {
        return;
    }

    el_lib_async_atomic_set(&hw_active, 0);
    el_linux_snd_mixer_close(hw_mixer);
    hw_mixer = NULL;
    hw_gain = -1;
}

static void device_follow(const char *sink)
{
    char device[80];
    char name[16];
    struct el_sys_sound_chunk next = chunk;
    float volume;
    int target;

    if (el_linux_sound_alsa_target(device, sizeof(device), name, sizeof(name)))
    {
        debug_warn("audio follow: %s has no ALSA card, staying on %s", sink, el_linux_sound_device_get());
        return;
    }

    volume = el_linux_pipewire_default_volume();
    target = volume >= 0 ? (int)(volume * GAIN_ONE + 0.5f) : -1;

    if (worker_pause())
    {
        debug_warn("audio follow: audio thread did not pause");
        return;
    }

    el_sys_sound_close();
    mixer_close();
    el_linux_sound_alsa_follow(device, name);
    mixer_open(target);

    if (el_sys_sound_open(&next))
    {
        debug_error("audio follow: open %s failed", el_linux_sound_device_get());
    }
    else if (next.period != chunk.period || next.channels != chunk.channels)
    {
        chunk = next;

        if (buffers_alloc())
        {
            debug_error("audio follow: out of memory");
        }
    }

    worker_resume();
    el_linux_pipewire_default_follow(sink, volume);

    for (int i = 0; i < GAIN_WAIT_STEPS && target >= 0; i++)
    {
        int gain = el_linux_pipewire_gain();

        if (gain - target <= GAIN_ONE / 100 && target - gain <= GAIN_ONE / 100)
        {
            break;
        }

        usleep(GAIN_WAIT_US);
    }

    hw_gain = hw_mixer ? el_linux_pipewire_gain() : -1;
    debug_info("audio follow: now playing on %s (volume %.2f)", el_linux_sound_device_get(), volume);
}

static int watcher_run(void *arg)
{
    char sink[256];
    char skipped[256] = "";

    (void)arg;

    while (el_lib_async_atomic_get(&watching))
    {
        for (int i = 0; i < WATCH_STEPS && el_lib_async_atomic_get(&watching); i++)
        {
            usleep(WATCH_STEP_US);
            mixer_sync();
        }

        if (!el_lib_async_atomic_get(&watching) || !el_linux_sound_alsa_active())
        {
            continue;
        }

        if (!el_linux_pipewire_default_changed(sink, sizeof(sink)) || !strcmp(sink, skipped))
        {
            continue;
        }

        snprintf(skipped, sizeof(skipped), "%s", sink);
        device_follow(sink);

        if (!el_linux_pipewire_default_changed(sink, sizeof(sink)))
        {
            skipped[0] = '\0';
        }
    }

    return 0;
}

int el_sys_audio_scheduler_init(struct el_sys_sound_chunk *c)
{
    if (el_sys_sound_open(c))
    {
        return 1;
    }

    chunk = *c;

    return buffers_alloc();
}

int el_sys_audio_schedule_play(void)
{
    if (el_lib_async_atomic_swap(&running, 1))
    {
        return 1;
    }

    el_lib_async_atomic64_set(&now_frame, 0);

    if (el_lib_async_start(&worker, worker_run, NULL))
    {
        el_lib_async_atomic_set(&running, 0);
        return 1;
    }

    if (el_linux_sound_alsa_active())
    {
        mixer_open(-1);
        el_lib_async_atomic_set(&watching, 1);

        if (el_lib_async_start(&watcher, watcher_run, NULL))
        {
            el_lib_async_atomic_set(&watching, 0);
        }
    }

    return 0;
}

int el_sys_audio_schedule_push(const struct el_sys_audio_data *data, int64_t start)
{
    if (!data || data->rate != (int)chunk.rate)
    {
        return 1;
    }

    el_lib_async_mutex_lock(&lock);

    int full = pending_count >= VOICE_MAX;
    if (!full)
    {
        pending[pending_count++] = (struct el_sys_audio_voice){ data, start, 0 };
    }

    el_lib_async_mutex_unlock(&lock);

    return full;
}

void el_sys_audio_schedule_clear(void)
{
    for (int round = 0; round < 2; round++)
    {
        el_lib_async_mutex_lock(&lock);
        pending_count = 0;
        el_lib_async_mutex_unlock(&lock);

        if (!el_lib_async_atomic_get(&running))
        {
            voice_count = 0;
            continue;
        }

        el_lib_async_atomic_set(&clear_request, 1);

        for (int i = 0; i < CLEAR_WAIT_MAX && el_lib_async_atomic_get(&clear_request); i++)
        {
            usleep(CLEAR_WAIT_US);
        }
    }
}

int64_t el_sys_audio_schedule_now(void)
{
    return el_lib_async_atomic64_get(&now_frame);
}

void el_sys_audio_scheduler_free(void)
{
    if (el_lib_async_atomic_swap(&watching, 0))
    {
        el_lib_async_wait(&watcher);
    }

    mixer_close();

    if (el_lib_async_atomic_swap(&running, 0))
    {
        el_lib_async_wait(&worker);
    }

    el_sys_sound_close();

    buffers_free();
    voice_count = 0;
    pending_count = 0;
}
