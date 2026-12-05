#include "el_linux_pipewire_helper.h"
#include <spa/param/audio/raw-utils.h>
#include <string.h>

#define BLOCK 1024

static void ring_trim(struct el_audio_ring *ring, unsigned long keep)
{
    float skip[BLOCK];
    unsigned long used = el_audio_ring_used(ring);

    while (used > keep)
    {
        unsigned long n = used - keep < BLOCK ? used - keep : BLOCK;

        used -= el_audio_ring_read(ring, skip, n);
    }
}

static void stream_take(struct el_linux_pipewire_stream *s, struct spa_data *d)
{
    el_audio_ring_write(s->ring, SPA_PTROFF(d->data, d->chunk->offset, const float), d->chunk->size / sizeof(float));
}

static void stream_fill(struct el_linux_pipewire_stream *s, struct pw_buffer *b, struct spa_data *d)
{
    float *dst = d->data;
    unsigned long n = d->maxsize / sizeof(float);

    if (b->requested)
    {
        unsigned long want = b->requested * s->channels;
        n = want < n ? want : n;
    }

    if (s->trim)
    {
        ring_trim(s->ring, n * 2);
    }

    unsigned long got = el_audio_ring_read(s->ring, dst, n);

    if (got < n)
    {
        el_lib_async_atomic_add(&s->underruns, 1);
        memset(dst + got, 0, (n - got) * sizeof(float));
    }

    d->chunk->offset = 0;
    d->chunk->stride = sizeof(float) * s->channels;
    d->chunk->size = n * sizeof(float);
}

static void on_process(void *data)
{
    struct el_linux_pipewire_stream *s = data;
    struct pw_buffer *b = pw_stream_dequeue_buffer(s->stream);

    if (!b)
    {
        return;
    }

    struct spa_data *d = &b->buffer->datas[0];

    if (d->data && s->output)
    {
        stream_fill(s, b, d);
    }
    else if (d->data)
    {
        stream_take(s, d);
    }

    pw_stream_queue_buffer(s->stream, b);
}

static const struct pw_stream_events events = {
    PW_VERSION_STREAM_EVENTS,
    .process = on_process,
};

int el_linux_pipewire_ctx_init(struct el_linux_pipewire_ctx *ctx, const char *name)
{
    memset(ctx, 0, sizeof(*ctx));

    pw_init(NULL, NULL);
    ctx->ready = 1;

    ctx->loop = pw_thread_loop_new(name, NULL);
    ctx->context = ctx->loop ? pw_context_new(pw_thread_loop_get_loop(ctx->loop), NULL, 0) : NULL;
    ctx->core = ctx->context ? pw_context_connect(ctx->context, NULL, 0) : NULL;

    if (!ctx->core)
    {
        el_linux_pipewire_ctx_free(ctx);
        return 1;
    }

    return 0;
}

int el_linux_pipewire_ctx_start(struct el_linux_pipewire_ctx *ctx)
{
    return !ctx->loop || pw_thread_loop_start(ctx->loop) < 0;
}

void el_linux_pipewire_ctx_stop(struct el_linux_pipewire_ctx *ctx)
{
    if (ctx->loop)
    {
        pw_thread_loop_stop(ctx->loop);
    }
}

void el_linux_pipewire_ctx_free(struct el_linux_pipewire_ctx *ctx)
{
    if (ctx->core)
    {
        pw_core_disconnect(ctx->core);
    }

    if (ctx->context)
    {
        pw_context_destroy(ctx->context);
    }

    if (ctx->loop)
    {
        pw_thread_loop_destroy(ctx->loop);
    }

    if (ctx->ready)
    {
        pw_deinit();
    }

    memset(ctx, 0, sizeof(*ctx));
}

int el_linux_pipewire_stream_open(
    struct el_linux_pipewire_stream *stream,
    struct el_linux_pipewire_ctx *ctx,
    const struct el_linux_pipewire_stream_config *config
)
{
    memset(stream, 0, sizeof(*stream));
    stream->ring = config->ring;
    stream->channels = config->channels;
    stream->output = config->output;
    stream->trim = config->trim;
    stream->stream = pw_stream_new(ctx->core, config->name, config->props);

    if (!stream->stream)
    {
        return 1;
    }

    pw_stream_add_listener(stream->stream, &stream->listener, &events, stream);

    uint8_t buf[1024];
    struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(buf, sizeof(buf));
    const struct spa_pod *params[1] = {
        spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat,
            &SPA_AUDIO_INFO_RAW_INIT(.format = SPA_AUDIO_FORMAT_F32, .channels = config->channels, .rate = config->rate,
                .position = { SPA_AUDIO_CHANNEL_FL, SPA_AUDIO_CHANNEL_FR })),
    };

    enum pw_stream_flags flags = PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS;

    if (config->autoconnect)
    {
        flags |= PW_STREAM_FLAG_AUTOCONNECT;
    }

    return pw_stream_connect(stream->stream, config->output ? PW_DIRECTION_OUTPUT : PW_DIRECTION_INPUT, PW_ID_ANY, flags, params, 1) < 0;
}

void el_linux_pipewire_stream_close(struct el_linux_pipewire_stream *stream)
{
    if (stream->stream)
    {
        pw_stream_destroy(stream->stream);
        stream->stream = NULL;
    }
}

void el_linux_pipewire_ring_push(struct el_audio_ring *ring, const int16_t *in, unsigned long n)
{
    float block[BLOCK];

    while (n)
    {
        unsigned long count = n < BLOCK ? n : BLOCK;

        for (unsigned long i = 0; i < count; i++)
        {
            block[i] = in[i] / 32768.0f;
        }

        el_audio_ring_write(ring, block, count);
        in += count;
        n -= count;
    }
}
