// made by Claude

#include "el_bms_parser.h"
#include "el_debug.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *el_bms_file_read(const char *path)
{
    FILE *f = fopen(path, "rb");

    if (!f)
    {
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char *text = size >= 0 ? malloc((size_t)size + 1) : NULL;

    if (text)
    {
        text[fread(text, 1, (size_t)size, f)] = '\0';
    }

    fclose(f);

    return text;
}

char *el_bms_line_next(char **cursor)
{
    char *line = *cursor;
    char *end = strchr(line, '\n');

    *cursor = end ? end + 1 : NULL;

    if (end)
    {
        *end = '\0';
    }

    size_t len = strlen(line);
    if (len && line[len - 1] == '\r')
    {
        line[len - 1] = '\0';
    }

    while (*line == ' ' || *line == '\t')
    {
        line++;
    }

    return line;
}

int el_bms_init(const char *path, int rate, struct el_bms *out)
{
    char *text = el_bms_file_read(path);

    if (!text)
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

    for (char *cursor = text; cursor;)
    {
        char *line = el_bms_line_next(&cursor);

        if (line[0] == '#')
        {
            el_bms_parse_line(p, line);
        }
    }

    free(text);

    el_bms_timing(p, rate);

    el_lib_vec_free(&p->events);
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

    el_lib_vec_free(&bms->notes);
    el_lib_vec_free(&bms->bgm);
}
