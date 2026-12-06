#include "el_linux.h"
#include "el_lib_vec.h"
#include "el_debug.h"

#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

#define LINUX_DEV_INPUT "/dev/input"

int el_linux_input_events_get(el_sys_input_fds *out)
{
    DIR *dev_input = opendir(LINUX_DEV_INPUT);

    if (!dev_input)
    {
        return 0;
    }

    struct dirent *entry;
    while ((entry = readdir(dev_input)))
    {
        char path[sizeof(LINUX_DEV_INPUT) + sizeof(entry->d_name) + 1];
        int fd;

        if (strncmp(entry->d_name, "event", 5))
        {
            continue;
        }

        snprintf(path, sizeof(path), LINUX_DEV_INPUT "/%s", entry->d_name);

        if ((fd = open(path, O_RDONLY | O_NONBLOCK)) < 0)
        {
            debug_warn("open %s: %s", path, strerror(errno));
            continue;
        }

        el_lib_vec_push(out, fd);
    }

    closedir(dev_input);

    return 0;
}
