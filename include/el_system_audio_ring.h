#ifndef EL_SYS_AUDIO_RING_H
#define EL_SYS_AUDIO_RING_H

#include "el_lib_async.h"

#define EL_SYS_AUDIO_RING_SIZE 16384

struct el_sys_audio_ring {
    float                       data[EL_SYS_AUDIO_RING_SIZE];
    el_lib_async_atomic_size    head;
    el_lib_async_atomic_size    tail;
};

void            el_sys_audio_ring_write(struct el_sys_audio_ring *r, const float *in, unsigned long n);
unsigned long   el_sys_audio_ring_read(struct el_sys_audio_ring *r, float *out, unsigned long n);
unsigned long   el_sys_audio_ring_used(struct el_sys_audio_ring *r);

#endif
