// made by Claude

#ifdef EL_TEST_BMS_LIBRARY

#define _DEFAULT_SOURCE

#include "el_bms.h"
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);

    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 && argv[1][0] ? argv[1] : "tests/assets";

    printf("ELAINABLE BMS TEST BMS LIBRARY\n");

    double start = now();

    if (el_bms_library_start(dir))
    {
        printf("failed start scan %s\n", dir);
        return 1;
    }

    size_t shown = 0;

    while (!el_bms_library_done() || shown < el_bms_library_count())
    {
        struct el_bms_header h;

        while (!el_bms_library_get(shown, &h))
        {
            printf("%3zu  %6.1f ms  lv %2d  %6.1f bpm  %s / %s\n", shown, (now() - start) * 1000, h.level, h.bpm, h.title, h.artist);
            shown++;
        }

        usleep(1000);
    }

    printf("done: %zu charts in %.1f ms\n", shown, (now() - start) * 1000);

    el_bms_library_free();

    return 0;
}

#endif
