#ifndef EL_LINUX_PIPEWIRE_HELPER_H
#define EL_LINUX_PIPEWIRE_HELPER_H

#include "el_system_audio_ring.h"
#include "el_lib_async.h"
#include "el_linux_pw.h"
#include <stdint.h>

struct el_linux_pipewire_ctx {
    struct el_linux_pw          *pw;
};

struct el_linux_pipewire_stream_config {
    const char                  *name;
    struct el_linux_pw_props    *props;
    struct el_sys_audio_ring        *ring;
    unsigned int                rate;
    unsigned int                channels;
    int                         output;
    int                         autoconnect;
    int                         trim;
};

struct el_linux_pipewire_stream {
    struct el_linux_pw_stream   *stream;
    struct el_sys_audio_ring        *ring;
    unsigned int                channels;
    int                         output;
    int                         trim;
    el_lib_async_atomic         underruns;
};

int     el_linux_pipewire_ctx_init(struct el_linux_pipewire_ctx *ctx, const char *name);
int     el_linux_pipewire_ctx_start(struct el_linux_pipewire_ctx *ctx);
void    el_linux_pipewire_ctx_stop(struct el_linux_pipewire_ctx *ctx);
void    el_linux_pipewire_ctx_free(struct el_linux_pipewire_ctx *ctx);

int     el_linux_pipewire_stream_open(
    struct el_linux_pipewire_stream *stream,
    struct el_linux_pipewire_ctx *ctx,
    const struct el_linux_pipewire_stream_config *config
);
void    el_linux_pipewire_stream_close(struct el_linux_pipewire_stream *stream);

void    el_linux_pipewire_ring_push(struct el_sys_audio_ring *ring, const int16_t *in, unsigned long n);

#endif
