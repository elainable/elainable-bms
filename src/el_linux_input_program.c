#ifdef EL_INPUT_PROGRAM

#include "el_linux_input.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s socket\n", argv[0]);
        return 1;
    }

    el_sys_input_fds fds = {0};
    el_linux_input_keyboard_get(&fds);

    int failed = el_linux_input_fds_send(argv[1], &fds);

    el_linux_input_fds_free(&fds);
    el_lib_vec_free(&fds);

    return failed;
}

#endif
