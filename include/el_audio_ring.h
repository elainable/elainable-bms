#ifndef EL_AUDIO_RING_H
#define EL_AUDIO_RING_H

#include <stdatomic.h>

#define EL_AUDIO_RING_SIZE 16384

struct el_audio_ring {
    float                   data[EL_AUDIO_RING_SIZE];
    _Atomic unsigned long   head;
    _Atomic unsigned long   tail;
};

void            el_audio_ring_write(struct el_audio_ring *r, const float *in, unsigned long n);
unsigned long   el_audio_ring_read(struct el_audio_ring *r, float *out, unsigned long n);
unsigned long   el_audio_ring_used(struct el_audio_ring *r);

#endif
