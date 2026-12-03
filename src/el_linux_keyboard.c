#include "el_common.h"
#include "el_linux.h"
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

el_input_fds el_linux_keyboard_get(el_input_fds *fds)
{
    el_input_fds keyboard_fds = {0};
    while (fds->len)
    {
        int fd = el_vec_pop(fds);

        if (is_keyboard(fd))
        {
#ifdef EL_DEBUG
            printf("keyboard fd %d\n", fd);
#endif
            el_vec_push(&keyboard_fds, fd);
        }
        else
        {
            close(fd);
        }
    }

    el_vec_free(fds);

    return keyboard_fds;
}
