#include "el_input.h"
#include <stddef.h>

static el_input_event_callback event_callback;

void el_input_event_register(el_input_event_callback callback)
{
    event_callback = callback;
}

void el_input_event_emit(const struct el_input_data *data, void *user)
{
    if (event_callback)
    {
        event_callback(data, user);
    }
}
