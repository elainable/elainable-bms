#ifndef EL_LINUX_H
#define EL_LINUX_H

#include "el_common.h"
#include <stddef.h>

typedef EL_VEC(int) el_input_fds;

typedef struct {
    long long   time_us;
    int         code;
    int         pressed;
} el_key_event;

typedef void (*el_key_callback)(const el_key_event *event, void *user);

int el_linux_events_open(el_input_fds *fds);
int el_linux_root_drop(void);
el_input_fds el_linux_keyboard_get(el_input_fds *fds);
int el_linux_keyboard_poll(el_input_fds *fds, int timeout_ms,
                           el_key_callback callback, void *user);

#endif
