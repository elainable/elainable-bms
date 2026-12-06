#include "el_system_input.h"
#include <stddef.h>

static el_sys_input_event_callback event_callback;

void el_sys_input_event_register(el_sys_input_event_callback callback)
{
    event_callback = callback;
}

void el_sys_input_event_emit(const struct el_sys_input_data *data, void *user)
{
    if (event_callback)
    {
        event_callback(data, user);
    }
}
