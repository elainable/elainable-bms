#include "el_input.h"
#include <pthread.h>
#include <stdatomic.h>

static pthread_t input_pthread;
static _Atomic int running;

void el_input_worker_init(el_input_worker worker, void *args)
{
    atomic_store(&running, 1);
    pthread_create(&input_pthread, NULL, worker, args);
}

void el_input_worker_free(void)
{
    if (!atomic_exchange(&running, 0))
    {
        return;
    }

    pthread_join(input_pthread, NULL);
}

int el_input_worker_running(void)
{
    return atomic_load(&running);
}
