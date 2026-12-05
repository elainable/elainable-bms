#ifdef EL_TEST_LINUX_SOUND_DEVICE

#include "el_linux.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    printf("ELAINABLE BMS TEST LINUX SOUND DEVICE\n");

    el_linux_sound_devices devices = {0};
    el_linux_sound_devices_init(&devices);

    for (size_t i = 0; i < devices.len; i++)
    {
        printf("%2zu: %-24s %s\n", i, devices.ptr[i].id, devices.ptr[i].name);
    }

    char hw[96];
    if (el_linux_sound_default_hw(hw, sizeof(hw)))
    {
        printf("default hw: not found\n");
    }
    else
    {
        printf("default hw: %s\n", hw);
    }

    const char *device = getenv("EL_SOUND_DEVICE");
    if (device && device[0] && el_linux_sound_device_set(device))
    {
        printf("failed set device %s\n", device);
    }

    printf("selected: %s\n", el_linux_sound_device_get());

    el_lib_vec_free(&devices);

    return 0;
}

#endif
