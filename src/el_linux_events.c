#include "el_linux.h"
#include "el_common.h"

#include <fcntl.h>
#include <dirent.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>

#define LINUX_DEV_INPUT "/dev/input"

int el_linux_events_open(el_input_fds *fds)
{
    DIR *dev_input = opendir(LINUX_DEV_INPUT);

    if (!dev_input)
    {
        return 0;
    }

    struct dirent *entry;
    while ((entry = readdir(dev_input)))
    {
        char path[32];
        int fd;

        if (strncmp(entry->d_name, "event", 5))
        {
            continue;
        }

        snprintf(path, sizeof(path), LINUX_DEV_INPUT "/%s", entry->d_name);

        if ((fd = open(path, O_RDONLY | O_NONBLOCK)) < 0)
        {
#ifdef EL_DEBUG_LINUX
            perror(path);
#endif
            continue;
        }

        el_vec_push(fds, fd);
    }

    closedir(dev_input);

    return 0;
}
