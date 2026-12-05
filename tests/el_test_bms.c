// made by Claude

#ifdef EL_TEST_BMS

#include "el_bms.h"
#include <stdio.h>

#define RATE 48000

int main(int argc, char **argv)
{
    printf("ELAINABLE BMS TEST BMS\n");

    if (argc < 2 || !argv[1][0])
    {
        printf("usage: make test-bms FILE=song.bms\n");
        return 1;
    }

    struct el_bms bms;
    if (el_bms_init(argv[1], RATE, &bms))
    {
        printf("failed parse %s\n", argv[1]);
        return 1;
    }

    int wavs = 0;
    for (int i = 0; i < EL_BMS_ID_MAX; i++)
    {
        wavs += bms.wav[i] != NULL;
    }

    size_t ln = 0;
    for (size_t i = 0; i < bms.notes.len; i++)
    {
        ln += bms.notes.ptr[i].end > bms.notes.ptr[i].frame;
    }

    printf("title: %s\nartist: %s\nbpm: %.2f\nwav: %d\nnotes: %zu (long %zu)\nbgm: %zu\n",
           bms.title, bms.artist, bms.bpm, wavs, bms.notes.len, ln, bms.bgm.len);

    for (size_t i = 0; i < bms.notes.len && i < 20; i++)
    {
        struct el_bms_note *n = &bms.notes.ptr[i];
        printf("note %3zu: %8.3f s  lane %d  wav %s", i, (double)n->frame / RATE, n->lane, bms.wav[n->wav] ? bms.wav[n->wav] : "-");
        if (n->end > n->frame)
        {
            printf("  long to %.3f s", (double)n->end / RATE);
        }
        printf("\n");
    }

    for (size_t i = 0; i < bms.bgm.len && i < 5; i++)
    {
        struct el_bms_note *n = &bms.bgm.ptr[i];
        printf("bgm  %3zu: %8.3f s  wav %s\n", i, (double)n->frame / RATE, bms.wav[n->wav] ? bms.wav[n->wav] : "-");
    }

    el_bms_free(&bms);

    return 0;
}

#endif
