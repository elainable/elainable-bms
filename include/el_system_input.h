#ifndef EL_SYS_INPUT_H
#define EL_SYS_INPUT_H

struct el_sys_input_data {
    long long   time_us;
    int         code;
    int         pressed;
};

typedef void (*el_sys_input_event_callback)(const struct el_sys_input_data *input_data, void *user);

typedef int (*el_sys_input_worker)(void *args);

void el_sys_input_worker_init(el_sys_input_worker worker, void *args);
void el_sys_input_worker_free(void);
int  el_sys_input_worker_running(void);

void el_sys_input_event_register(el_sys_input_event_callback callback);
void el_sys_input_event_emit(const struct el_sys_input_data *data, void *user);

#endif
