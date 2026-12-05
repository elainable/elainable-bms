// made by Claude

#include "el_bms_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void text_copy(char *out, size_t size, const char *value)
{
    snprintf(out, size, "%s", value);
}

int el_bms_header_read(const char *path, struct el_bms_header *out)
{
    char *text = el_bms_file_read(path);

    if (!text)
    {
        return 1;
    }

    memset(out, 0, sizeof(*out));
    text_copy(out->path, sizeof(out->path), path);
    out->bpm = 130;

    for (char *cursor = text; cursor;)
    {
        char *line = el_bms_line_next(&cursor);

        if (line[0] != '#' || el_bms_is_channel(line))
        {
            continue;
        }

        const char *value = el_bms_header_value(line);

        if (el_bms_header_is(line, "#TITLE"))
        {
            text_copy(out->title, sizeof(out->title), value);
        }
        else if (el_bms_header_is(line, "#ARTIST"))
        {
            text_copy(out->artist, sizeof(out->artist), value);
        }
        else if (el_bms_header_is(line, "#GENRE"))
        {
            text_copy(out->genre, sizeof(out->genre), value);
        }
        else if (el_bms_header_is(line, "#BPM"))
        {
            out->bpm = atof(value);
        }
        else if (el_bms_header_is(line, "#PLAYLEVEL"))
        {
            out->level = atoi(value);
        }
        else if (el_bms_header_is(line, "#DIFFICULTY"))
        {
            out->difficulty = atoi(value);
        }
    }

    free(text);

    return 0;
}
