#include "el_debug.h"
#include "el_input.h"
#include "el_linux.h"
#include <linux/input.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

static void on_key(const struct el_input_data *data, void *user)
{
    (void)user;

    printf("%lld key=%d %s\n", data->time_us, data->code, data->pressed ? "down" : "up");
}

int main(void)
{
    printf("ELAINABLE BMS\n");

    el_input_fds fds = {0};
    el_linux_input_events_get(&fds);

    if (!fds.len)
    {
        debug_info("no keyboard opened, run with sudo");
        return 1;
    }

    el_input_event_register(on_key);
    el_input_worker_init(el_linux_input_worker, &fds);

    for (;;)
    {
        /* */
    }

    for (size_t i = 0; i < fds.len; i++)
    {
        close(fds.ptr[i]);
    }

    el_input_worker_free();
    el_vec_free(&fds);

    return 0;
}
