#include "el_lib_async.h"
#include "el_system_audio_ring.h"

void el_sys_audio_ring_write(struct el_sys_audio_ring *r, const float *in, unsigned long n)
{
    unsigned long head = el_lib_async_atomic_size_get(&r->head);
    unsigned long tail = el_lib_async_atomic_size_acquire(&r->tail);

    for (unsigned long i = 0; i < n && head - tail < EL_SYS_AUDIO_RING_SIZE; i++, head++)
    {
        r->data[head % EL_SYS_AUDIO_RING_SIZE] = in[i];
    }

    el_lib_async_atomic_size_release(&r->head, head);
}

unsigned long el_sys_audio_ring_read(struct el_sys_audio_ring *r, float *out, unsigned long n)
{
    unsigned long tail = el_lib_async_atomic_size_get(&r->tail);
    unsigned long head = el_lib_async_atomic_size_acquire(&r->head);
    unsigned long i = 0;

    for (; i < n && tail != head; i++, tail++)
    {
        out[i] = r->data[tail % EL_SYS_AUDIO_RING_SIZE];
    }

    el_lib_async_atomic_size_release(&r->tail, tail);

    return i;
}

unsigned long el_sys_audio_ring_used(struct el_sys_audio_ring *r)
{
    unsigned long tail = el_lib_async_atomic_size_get(&r->tail);
    unsigned long head = el_lib_async_atomic_size_acquire(&r->head);

    return head - tail;
}
