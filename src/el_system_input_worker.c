#include "el_system_input.h"
#include "el_lib_async.h"

static struct el_lib_async task;
static el_lib_async_atomic running;

void el_sys_input_worker_init(el_sys_input_worker worker, void *args)
{
    el_lib_async_atomic_set(&running, 1);

    if (el_lib_async_start(&task, worker, args))
    {
        el_lib_async_atomic_set(&running, 0);
    }
}

void el_sys_input_worker_free(void)
{
    if (!el_lib_async_atomic_swap(&running, 0))
    {
        return;
    }

    el_lib_async_wait(&task);
}

int el_sys_input_worker_running(void)
{
    return el_lib_async_atomic_get(&running);
}
