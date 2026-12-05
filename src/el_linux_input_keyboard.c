#include "el_lib_vec.h"
#include "el_linux.h"
#include "el_debug.h"
#include <stddef.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int has_key(const unsigned long *keys, int key)
{
    size_t bits = sizeof(*keys) * 8;
    size_t index = key / bits;
    size_t shift = key % bits;

    return (keys[index] >> shift) & 1;
}

static int is_keyboard(int fd)
{
    unsigned long keys[KEY_CNT / (sizeof(unsigned int) * 8) + 1] = {0};

    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0)
    {
        return 0;
    }

    for (int key = KEY_ESC; key <= KEY_D; key++)
    {
        if (!has_key(keys, key))
        {
            return 0;
        }
    }

    return 1;
}

int el_linux_input_keyboard_get(el_input_fds *out)
{
    el_input_fds fds = {0};
    el_linux_input_events_get(&fds);

    while (fds.len)
    {
        int fd = el_lib_vec_pop(&fds);

        if (is_keyboard(fd))
        {
            debug_info("keyboard fd %d", fd);
            el_lib_vec_push(out, fd);
        }
        else
        {
            close(fd);
        }
    }

    el_lib_vec_free(&fds);

    return 0;
}
