#ifdef EL_TEST_LIB_ASYNC

#define _DEFAULT_SOURCE

#include "el_lib_async.h"
#include <stdio.h>
#include <unistd.h>

static int slow_task(void *arg)
{
    usleep(200000);

    return *(int *)arg * 2;
}

static void square(int index, void *arg)
{
    long *out = arg;

    out[index] = (long)index * index;
}

int main(void)
{
    printf("ELAINABLE BMS TEST LIB ASYNC\n");
    printf("cores: %d\n", el_lib_async_cores());

    struct el_lib_async task;
    int value = 21;
    int polls = 0;

    el_lib_async_start(&task, slow_task, &value);

    while (!el_lib_async_done(&task))
    {
        polls++;
        usleep(10000);
    }

    printf("task result: %d (expect 42), polled %d times while running\n", el_lib_async_wait(&task), polls);

    long out[1000];
    long sum = 0;

    el_lib_async_for(1000, square, out);

    for (int i = 0; i < 1000; i++)
    {
        sum += out[i];
    }

    printf("parallel for sum: %ld (expect 332833500)\n", sum);

    return 0;
}

#endif
