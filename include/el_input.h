#ifndef EL_INPUT_H
#define EL_INPUT_H

struct el_input_data {
    long long   time_us;
    int         code;
    int         pressed;
};

typedef void (*el_key_callback)(const struct el_input_data *input_data, void *user);

#endif
