#include "el_linux_pipewire_node.h"
#include "el_audio_ring.h"
#include <stdatomic.h>
#include <spa/param/audio/format-utils.h>

#define BLOCK 1024

static struct el_audio_ring mix;
static struct pw_stream *game;
static struct spa_hook listener;
static unsigned int game_channels;
static _Atomic int opened;

static void mix_trim(unsigned long keep)
{
    float skip[BLOCK];
    unsigned long used = el_audio_ring_used(&mix);

    while (used > keep)
    {
        unsigned long n = used - keep < BLOCK ? used - keep : BLOCK;

        used -= el_audio_ring_read(&mix, skip, n);
    }
}

static void on_process(void *user)
{
    (void)user;

    struct pw_buffer *b = pw_stream_dequeue_buffer(game);
    if (!b)
    {
        return;
    }

    struct spa_data *d = &b->buffer->datas[0];
    float *dst = d->data;

    if (!dst)
    {
        pw_stream_queue_buffer(game, b);
        return;
    }

    unsigned long n = d->maxsize / sizeof(float);
    if (b->requested)
    {
        unsigned long want = b->requested * game_channels;
        n = want < n ? want : n;
    }

    mix_trim(n * 2);

    unsigned long got = el_audio_ring_read(&mix, dst, n);
    for (unsigned long i = got; i < n; i++)
    {
        dst[i] = 0;
    }

    d->chunk->offset = 0;
    d->chunk->stride = sizeof(float) * game_channels;
    d->chunk->size = n * sizeof(float);

    pw_stream_queue_buffer(game, b);
}

static const struct pw_stream_events events = {
    PW_VERSION_STREAM_EVENTS,
    .process = on_process,
};

void el_linux_pipewire_game_create(struct pw_core *core, unsigned int rate, unsigned int channels)
{
    game_channels = channels;
    game = pw_stream_new(core, EL_PIPEWIRE_GAME,
        pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio",
            PW_KEY_MEDIA_CATEGORY, "Playback",
            PW_KEY_MEDIA_ROLE, "Game",
            PW_KEY_NODE_NAME, EL_PIPEWIRE_GAME,
            PW_KEY_NODE_DESCRIPTION, "Elainable BMS Game",
            PW_KEY_TARGET_OBJECT, EL_PIPEWIRE_SINK,
            "node.dont-move", "true",
            PW_KEY_NODE_DONT_RECONNECT, "true",
            NULL));

    pw_stream_add_listener(game, &listener, &events, NULL);

    uint8_t buf[1024];
    struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(buf, sizeof(buf));
    const struct spa_pod *params[1] = {
        spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat,
            &SPA_AUDIO_INFO_RAW_INIT(.format = SPA_AUDIO_FORMAT_F32, .channels = channels, .rate = rate,
                .position = { SPA_AUDIO_CHANNEL_FL, SPA_AUDIO_CHANNEL_FR })),
    };

    pw_stream_connect(game, PW_DIRECTION_OUTPUT, PW_ID_ANY,
        PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS, params, 1);

    atomic_store(&opened, 1);
}

void el_linux_pipewire_game_free(void)
{
    atomic_store(&opened, 0);

    if (game)
    {
        pw_stream_destroy(game);
        game = NULL;
    }
}

void el_linux_pipewire_write(const int16_t *in, unsigned long n)
{
    float block[BLOCK];

    if (!atomic_load(&opened))
    {
        return;
    }

    while (n)
    {
        unsigned long count = n < BLOCK ? n : BLOCK;

        for (unsigned long i = 0; i < count; i++)
        {
            block[i] = in[i] / 32768.0f;
        }

        el_audio_ring_write(&mix, block, count);
        in += count;
        n -= count;
    }
}
