#include "el_linux_pipewire_helper.h"
#include "el_linux_pw.h"
#include <string.h>

#define BLOCK 1024

static void ring_trim(struct el_sys_audio_ring *ring, unsigned long keep)
{
    float skip[BLOCK];
    unsigned long used = el_sys_audio_ring_used(ring);

    while (used > keep)
    {
        unsigned long n = used - keep < BLOCK ? used - keep : BLOCK;

        used -= el_sys_audio_ring_read(ring, skip, n);
    }
}

static void stream_fill(struct el_linux_pipewire_stream *s, float *dst, unsigned long n)
{
    if (s->trim)
    {
        ring_trim(s->ring, n * 2);
    }

    unsigned long got = el_sys_audio_ring_read(s->ring, dst, n);

    if (got < n)
    {
        el_lib_async_atomic_add(&s->underruns, 1);
        memset(dst + got, 0, (n - got) * sizeof(float));
    }
}

static void on_process(void *user, float *samples, unsigned long n)
{
    struct el_linux_pipewire_stream *s = user;

    if (s->output)
    {
        stream_fill(s, samples, n);
    }
    else
    {
        el_sys_audio_ring_write(s->ring, samples, n);
    }
}

int el_linux_pipewire_ctx_init(struct el_linux_pipewire_ctx *ctx, const char *name)
{
    ctx->pw = el_linux_pw_open(name);

    return !ctx->pw;
}

int el_linux_pipewire_ctx_start(struct el_linux_pipewire_ctx *ctx)
{
    return el_linux_pw_start(ctx->pw);
}

void el_linux_pipewire_ctx_stop(struct el_linux_pipewire_ctx *ctx)
{
    el_linux_pw_stop(ctx->pw);
}

void el_linux_pipewire_ctx_free(struct el_linux_pipewire_ctx *ctx)
{
    el_linux_pw_close(ctx->pw);
    ctx->pw = NULL;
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

    struct el_linux_pw_stream_config pw_config = {
        .name = config->name,
        .props = config->props,
        .rate = config->rate,
        .channels = config->channels,
        .output = config->output,
        .autoconnect = config->autoconnect,
    };

    stream->stream = el_linux_pw_stream_open(ctx->pw, &pw_config, on_process, stream);

    return !stream->stream;
}

void el_linux_pipewire_stream_close(struct el_linux_pipewire_stream *stream)
{
    el_linux_pw_stream_close(stream->stream);
    stream->stream = NULL;
}

void el_linux_pipewire_ring_push(struct el_sys_audio_ring *ring, const int16_t *in, unsigned long n)
{
    float block[BLOCK];

    while (n)
    {
        unsigned long count = n < BLOCK ? n : BLOCK;

        for (unsigned long i = 0; i < count; i++)
        {
            block[i] = in[i] / 32768.0f;
        }

        el_sys_audio_ring_write(ring, block, count);
        in += count;
        n -= count;
    }
}
