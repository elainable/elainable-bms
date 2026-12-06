#include "el_linux_input.h"
#include "el_system_input.h"
#include <poll.h>
#include <linux/input.h>
#include <unistd.h>

#define POLL_MAX 64
#define EVENT_MAX 64

static void events_read(int fd, el_sys_input_event_callback callback, void *user)
{
    struct input_event evs[EVENT_MAX];
    ssize_t n;

    while ((n = read(fd, evs, sizeof(evs))) > 0)
    {
        size_t count = (size_t)n / sizeof(*evs);

        for (size_t i = 0; i < count; i++)
        {
            if (evs[i].type != EV_KEY || evs[i].value == 2)
            {
                continue;
            }

            struct el_sys_input_data data = {
                .time_us = (long long)evs[i].time.tv_sec * 1000000 + evs[i].time.tv_usec,
                .code = evs[i].code,
                .pressed = evs[i].value,
            };

            callback(&data, user);
        }

        if (count < EVENT_MAX)
        {
            break;
        }
    }
}

int el_linux_input_poll(
    el_sys_input_fds *fds,
    int timeout_ms,
    el_sys_input_event_callback callback,
    void *user
)
{
    struct pollfd pfds[POLL_MAX];
    size_t len = fds->len < POLL_MAX ? fds->len : POLL_MAX;

    for (size_t i = 0; i < len; i++)
    {
        pfds[i].fd = fds->ptr[i];
        pfds[i].events = POLLIN;
        pfds[i].revents = 0;
    }

    if (poll(pfds, len, timeout_ms) <= 0)
    {
        return 0;
    }

    for (size_t i = 0; i < len; i++)
    {
        if (pfds[i].revents & POLLIN)
        {
            events_read(pfds[i].fd, callback, user);
        }
    }

    return 1;
}
