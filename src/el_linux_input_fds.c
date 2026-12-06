#include "el_linux.h"
#include <unistd.h>

void el_linux_input_fds_free(el_sys_input_fds *fds)
{
    for (size_t i = 0; i < fds->len; i++)
    {
        close(fds->ptr[i]);
    }
}
