#include "el_input.h"
#include "el_linux.h"

void *el_linux_input_worker(void *args)
{
    el_input_fds *fds = args;

    while (el_input_worker_running())
    {
        el_linux_input_poll(fds, 100, el_input_event_emit, NULL);
    }

    return NULL;
}
