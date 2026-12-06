#define _DEFAULT_SOURCE

#include "el_linux.h"
#include "el_linux_pipewire_helper.h"
#include "el_linux_pw.h"
#include "el_debug.h"
#include <stdio.h>
#include <unistd.h>

#define WAIT_US 100
#define WAIT_MAX 100

static struct el_sys_audio_ring ring;
static struct el_linux_pipewire_ctx ctx;
static struct el_linux_pipewire_stream stream;
static unsigned long fill_max;
static unsigned int play_rate;
static unsigned int play_channels;

int el_linux_sound_pipewire_open(struct el_sys_sound_chunk *chunk)
{
    char latency[32];
    char rate[32];

    if (ctx.pw)
    {
        return 1;
    }

    fill_max = chunk->period * chunk->periods * chunk->channels;
    play_rate = chunk->rate;
    play_channels = chunk->channels;

    snprintf(latency, sizeof(latency), "%lu/%u", chunk->period, chunk->rate);
    snprintf(rate, sizeof(rate), "1/%u", chunk->rate);

    if (el_linux_pipewire_ctx_init(&ctx, "el-sound"))
    {
        return 1;
    }

    struct el_linux_pipewire_stream_config config = {
        .name = "elainable-bms",
        .props = el_linux_pw_props(
            EL_LINUX_PW_KEY_MEDIA_TYPE,       "Audio",
            EL_LINUX_PW_KEY_MEDIA_CATEGORY,   "Playback",
            EL_LINUX_PW_KEY_MEDIA_ROLE,       "Game",
            EL_LINUX_PW_KEY_NODE_NAME,        "elainable-bms-play",
            EL_LINUX_PW_KEY_NODE_DESCRIPTION, "Elainable BMS",
            EL_LINUX_PW_KEY_NODE_LATENCY,     latency,
            EL_LINUX_PW_KEY_NODE_RATE,        rate,
            NULL),
        .ring = &ring,
        .rate = chunk->rate,
        .channels = chunk->channels,
        .output = 1,
        .autoconnect = 1,
    };

    if (el_linux_pipewire_stream_open(&stream, &ctx, &config) || el_linux_pipewire_ctx_start(&ctx))
    {
        el_linux_sound_pipewire_close();
        return 1;
    }

    debug_info("sound: pipewire stream, latency %s", latency);

    return 0;
}

int el_linux_sound_pipewire_write(const struct el_sys_audio_data *data)
{
    unsigned long n = (unsigned long)data->frames * data->channels;

    for (int i = 0; i < WAIT_MAX; i++)
    {
        unsigned long used = el_sys_audio_ring_used(&ring);

        if (used + n <= fill_max)
        {
            break;
        }

        unsigned long over = (used + n - fill_max) / play_channels;

        usleep((useconds_t)(over * 1000000UL / play_rate) + WAIT_US);
    }

    el_linux_pipewire_ring_push(&ring, data->samples, n);

    return 0;
}

void el_linux_sound_pipewire_close(void)
{
    if (!ctx.pw)
    {
        return;
    }

    el_linux_pipewire_ctx_stop(&ctx);
    el_linux_pipewire_stream_close(&stream);
    el_linux_pipewire_ctx_free(&ctx);

    debug_info("sound: pipewire stream closed, %d underruns", el_lib_async_atomic_get(&stream.underruns));
}
