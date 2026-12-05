#include "el_linux.h"
#include "el_input.h"
#include <poll.h>
#include <stdlib.h>
#include <sys/poll.h>
#include <linux/input.h>
#include <unistd.h>

int el_linux_input_poll(
    el_input_fds *fds,
    int timeout_ms,
    el_input_event_callback callback,
    void *user
)
{
    struct pollfd *pfds = malloc(fds->len * sizeof(struct pollfd));

    for (size_t i = 0; i < fds->len; i++)
    {
        pfds[i].fd = fds->ptr[i];
        pfds[i].events = POLLIN;
    }

    if (poll(pfds, fds->len, timeout_ms) <= 0)
    {
        free(pfds);
        return 0;
    }

    for (size_t i = 0; i < fds->len; i++)
    {
        struct input_event ev;

        if (!(pfds[i].revents & POLLIN))
        {
            continue;
        }

        while (read(pfds[i].fd, &ev, sizeof(ev)) == sizeof(ev))
        {
            if (ev.type != EV_KEY || ev.value == 2)
            {
                continue;
            }

            struct el_input_data data;

            data.time_us = (long long)ev.time.tv_sec * 1000000 + ev.time.tv_usec;
            data.code = ev.code;
            data.pressed = ev.value;

            callback(&data, user);
        }
    }

    free(pfds);

    return 1;
}
