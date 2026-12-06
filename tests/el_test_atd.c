#ifdef EL_TEST_ATD

#include "el_atd.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    printf("ELAINABLE BMS TEST ATD\n");

    if (argc < 2 || !argv[1][0])
    {
        printf("please set file argument FILE=something.ogg\n");
        return 1;
    }

    struct el_sys_audio_data s;
    if (el_atd_init(argv[1], &s))
    {
        printf("failed load %s\n", argv[1]);
        return 1;
    }

    int peak = 0;
    for (sf_count_t i = 0; i < s.frames * s.channels; i++)
    {
        int v = abs(s.samples[i]);
        if (v > peak)
        {
            peak = v;
        }
    }

    printf("file: %s\n", argv[1]);
    printf("rate: %d Hz\n", s.rate);
    printf("channels: %d\n", s.channels);
    printf("frames: %lld (%.2f s)\n", (long long)s.frames, (double)s.frames / s.rate);
    printf("peak: %d (%.1f%%)\n", peak, peak * 100.0 / 32767);

    free(s.samples);

    return 0;
}

#endif
