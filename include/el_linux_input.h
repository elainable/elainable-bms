#ifndef EL_LINUX_INPUT_H
#define EL_LINUX_INPUT_H

#include "el_lib_vec.h"
#include "el_system_input.h"

typedef EL_LIB_VEC(int) el_sys_input_fds;

void    el_linux_input_fds_free(el_sys_input_fds *fds);

int     el_linux_input_events_get(el_sys_input_fds *out);
int     el_linux_input_keyboard_get(el_sys_input_fds *out);
int     el_linux_input_keyboard_request(el_sys_input_fds *out);
int     el_linux_input_fds_send(const char *path, el_sys_input_fds *fds);

int     el_linux_input_poll(
    el_sys_input_fds *fds,
    int timeout_ms,
    el_sys_input_event_callback callback,
    void *user
);

int     el_linux_input_worker(void *args);

#endif
