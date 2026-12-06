#ifdef EL_TEST_LINUX_INPUT

#include "el_lib_vec.h"
#include "el_linux.h"
#include "el_system_input.h"
#include <stdio.h>

static void on_key(const struct el_sys_input_data *data, void *_)
{
    printf("%lld key=%d %s\n", data->time_us, data->code, data->pressed ? "down" : "up");
}

int main(void)
{
    printf("ELAINABLE BMS DEBUG LINUX\n");

    el_sys_input_fds keyboards = {0};
    el_linux_input_keyboard_get(&keyboards);
    el_lib_vec_debug(&keyboards, "%d");

    int err = el_linux_root_drop();
    if (err)
    {
        printf("failed root drop %d", err);
    }

    if (!keyboards.len)
    {
        printf("no keyboard opened\n");
        return 1;
    }

    for (;;)
    {
        el_linux_input_poll(&keyboards, -1, on_key, NULL);
    }
}

#endif
