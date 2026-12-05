// made by Claude

#include "el_game_play.h"
#include "el_audio.h"
#include "el_bms.h"
#include "el_game_judge.h"
#include "el_game_sound.h"
#include "el_lib_async.h"
#include <stdlib.h>
#include <sys/time.h>

#define LEAD_SEC 2
#define LOOKAHEAD_DIV 4

static struct el_bms bms;
static struct el_game_sound sound;
static int play_rate;
static int64_t offset;
static size_t bgm_next;
static int64_t start;
static int64_t f0;
static long long t0;
static el_lib_async_atomic started;

static struct el_lib_async load_task;
static const char *load_path;
static int load_rate;

static long long now_us(void)
{
    struct timeval tv;

    gettimeofday(&tv, NULL);

    return tv.tv_sec * 1000000LL + tv.tv_usec;
}

static int64_t frame_at(long long us)
{
    return f0 + (us - t0) * play_rate / 1000000 - start;
}

static int keysound(int lane, int64_t frame)
{
    int wav = 0;
    int64_t best = 0;

    for (size_t i = 0; i < bms.notes.len; i++)
    {
        const struct el_bms_note *n = &bms.notes.ptr[i];
        int64_t d = llabs(n->frame - frame);

        if (n->lane != lane)
        {
            continue;
        }

        if (!wav || d < best)
        {
            wav = n->wav;
            best = d;
        }
        else if (n->frame > frame)
        {
            break;
        }
    }

    return wav;
}

int el_game_play_init(const char *path, int rate)
{
    play_rate = rate;

    if (el_bms_init(path, rate, &bms))
    {
        return 1;
    }

    if (el_game_sound_init(&sound, &bms, path, rate) || el_game_judge_init(&bms, rate))
    {
        el_game_sound_free(&sound);
        el_bms_free(&bms);
        return 1;
    }

    return 0;
}

static int load_run(void *arg)
{
    (void)arg;

    return el_game_play_init(load_path, load_rate);
}

int el_game_play_load_start(const char *path, int rate)
{
    load_path = path;
    load_rate = rate;

    return el_lib_async_start(&load_task, load_run, NULL);
}

int el_game_play_load_done(void)
{
    return el_lib_async_done(&load_task);
}

int el_game_play_load_wait(void)
{
    return el_lib_async_wait(&load_task);
}

void el_game_play_free(void)
{
    el_lib_async_atomic_set(&started, 0);
    el_game_judge_free();
    el_game_sound_free(&sound);
    el_bms_free(&bms);
}

void el_game_play_offset(int ms)
{
    offset = (int64_t)ms * play_rate / 1000;
}

void el_game_play_start(int64_t delay)
{
    t0 = now_us();
    f0 = el_audio_schedule_now() - delay;
    start = f0 + (int64_t)play_rate * LEAD_SEC;
    bgm_next = 0;
    el_lib_async_atomic_set(&started, 1);
}

void el_game_play_key(int lane, int pressed, long long time_us)
{
    if (!el_lib_async_atomic_get(&started) || lane < 0)
    {
        return;
    }

    int64_t frame = frame_at(time_us) - offset;
    int wav = pressed ? keysound(lane, frame) : 0;

    if (wav && sound.wav[wav])
    {
        el_audio_schedule_push(sound.wav[wav], el_audio_schedule_now());
    }

    el_game_judge_key(lane, pressed, frame);
}

int64_t el_game_play_update(void)
{
    int64_t ahead = el_audio_schedule_now() + play_rate / LOOKAHEAD_DIV;

    while (bgm_next < bms.bgm.len && start + bms.bgm.ptr[bgm_next].frame < ahead)
    {
        const struct el_bms_note *n = &bms.bgm.ptr[bgm_next];
        struct el_audio_data *d = sound.wav[n->wav];

        if (d && el_audio_schedule_push(d, start + n->frame))
        {
            break;
        }

        bgm_next++;
    }

    int64_t now = frame_at(now_us());

    el_game_judge_update(now);

    return now;
}

const struct el_bms *el_game_play_chart(void)
{
    return &bms;
}
