#include "el_system_input.h"
#include "el_linux.h"

int el_linux_input_worker(void *args)
{
    el_sys_input_fds *fds = args;

    while (el_sys_input_worker_running())
    {
        el_linux_input_poll(fds, 100, el_sys_input_event_emit, NULL);
    }

    return 0;
}
