#include "el_audio_ring.h"

void el_audio_ring_write(struct el_audio_ring *r, const float *in, unsigned long n)
{
    unsigned long head = atomic_load_explicit(&r->head, memory_order_relaxed);
    unsigned long tail = atomic_load_explicit(&r->tail, memory_order_acquire);

    for (unsigned long i = 0; i < n && head - tail < EL_AUDIO_RING_SIZE; i++, head++)
    {
        r->data[head % EL_AUDIO_RING_SIZE] = in[i];
    }

    atomic_store_explicit(&r->head, head, memory_order_release);
}

unsigned long el_audio_ring_read(struct el_audio_ring *r, float *out, unsigned long n)
{
    unsigned long tail = atomic_load_explicit(&r->tail, memory_order_relaxed);
    unsigned long head = atomic_load_explicit(&r->head, memory_order_acquire);
    unsigned long i = 0;

    for (; i < n && tail != head; i++, tail++)
    {
        out[i] = r->data[tail % EL_AUDIO_RING_SIZE];
    }

    atomic_store_explicit(&r->tail, tail, memory_order_release);

    return i;
}

unsigned long el_audio_ring_used(struct el_audio_ring *r)
{
    unsigned long tail = atomic_load_explicit(&r->tail, memory_order_relaxed);
    unsigned long head = atomic_load_explicit(&r->head, memory_order_acquire);

    return head - tail;
}
