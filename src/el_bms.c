// made by Claude

#include "el_bms_parser.h"
#include "el_debug.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int el_bms_init(const char *path, int rate, struct el_bms *out)
{
    FILE *f = fopen(path, "r");
    char line[4096];

    if (!f)
    {
        debug_error("bms: open %s failed", path);
        return 1;
    }

    memset(out, 0, sizeof(*out));
    out->bpm = 130;

    struct el_bms_parser *p = calloc(1, sizeof(*p));
    p->bms = out;

    for (int m = 0; m < EL_BMS_MEASURE_MAX; m++)
    {
        p->length[m] = 1;
    }

    while (fgets(line, sizeof(line), f))
    {
        line[strcspn(line, "\r\n")] = '\0';

        if (line[0] == '#')
        {
            el_bms_parse_line(p, line);
        }
    }

    fclose(f);

    el_bms_timing(p, rate);

    el_vec_free(&p->events);
    free(p);

    return 0;
}

void el_bms_free(struct el_bms *bms)
{
    for (int i = 0; i < EL_BMS_ID_MAX; i++)
    {
        free(bms->wav[i]);
        bms->wav[i] = NULL;
    }

    el_vec_free(&bms->notes);
    el_vec_free(&bms->bgm);
}
