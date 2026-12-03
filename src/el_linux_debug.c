#include "el_common.h"
#include "el_linux.h"
#include "el_input.h"
#include <stdio.h>

#ifdef EL_DEBUG_LINUX

static void on_key(const struct el_input_data *data, void *_)
{
    printf("%lld key=%d %s\n", data->time_us, data->code, data->pressed ? "down" : "up");
}

int main()
{
    printf("ELAINABLE BMS DEBUG LINUX\n");

    el_input_fds fds = {0};
    el_linux_events_open(&fds);
    el_vec_debug(&fds, "%d");

    int err = el_linux_root_drop();
    if (err) {
        printf("failed root drop %d", err);
    }

    el_input_fds keyboards = el_linux_keyboard_get(&fds);
    el_vec_debug(&keyboards, "%d");

    if (!keyboards.len)
    {
        printf("no keyboard opened\n");
        return 1;
    }

    for (;;)
    {
        el_linux_keyboard_poll(&keyboards, -1, on_key, NULL);
    }
}

#endif
