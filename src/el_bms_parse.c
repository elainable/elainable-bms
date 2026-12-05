// made by Claude

#define _DEFAULT_SOURCE

#include "el_bms_parser.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

int el_bms_header_is(const char *line, const char *name)
{
    size_t n = strlen(name);

    return !strncasecmp(line, name, n) && (line[n] == ' ' || line[n] == '\t');
}

const char *el_bms_header_value(const char *line)
{
    while (*line && *line != ' ' && *line != '\t')
    {
        line++;
    }

    while (*line == ' ' || *line == '\t')
    {
        line++;
    }

    return line;
}

int el_bms_is_channel(const char *line)
{
    for (int i = 1; i <= 5; i++)
    {
        if (!isdigit((unsigned char)line[i]))
        {
            return 0;
        }
    }

    return line[6] == ':';
}

static void event_push(struct el_bms_parser *p, int measure, double pos, int kind, int channel, double value)
{
    struct el_bms_event e = { measure, pos, kind, channel, value };

    el_lib_vec_push(&p->events, e);
}

static void channel_parse(struct el_bms_parser *p, const char *line)
{
    int measure = (line[1] - '0') * 100 + (line[2] - '0') * 10 + (line[3] - '0');
    int channel = (line[4] - '0') * 10 + (line[5] - '0');
    const char *data = line + 7;
    int count = (int)strlen(data) / 2;

    if (channel == 2)
    {
        p->length[measure] = atof(data);
        return;
    }

    for (int i = 0; i < count; i++)
    {
        const char *pair = data + i * 2;
        double pos = (double)i / count;
        int id = el_bms_id36(pair);

        if (id <= 0)
        {
            continue;
        }

        if (channel == 3)
        {
            event_push(p, measure, pos, EL_BMS_EVENT_BPM, channel, el_bms_id16(pair));
        }
        else if (channel == 8 && p->bpms[id] > 0)
        {
            event_push(p, measure, pos, EL_BMS_EVENT_BPM, channel, p->bpms[id]);
        }
        else if (channel == 9 && p->stops[id] > 0)
        {
            event_push(p, measure, pos, EL_BMS_EVENT_STOP, channel, p->stops[id]);
        }
        else if (channel == 1 || el_bms_lane(channel) >= 0)
        {
            event_push(p, measure, pos, EL_BMS_EVENT_NOTE, channel, id);
        }
    }
}

static void header_parse(struct el_bms_parser *p, const char *line)
{
    struct el_bms *bms = p->bms;
    const char *value = el_bms_header_value(line);

    if (el_bms_header_is(line, "#TITLE"))
    {
        snprintf(bms->title, sizeof(bms->title), "%s", value);
    }
    else if (el_bms_header_is(line, "#ARTIST"))
    {
        snprintf(bms->artist, sizeof(bms->artist), "%s", value);
    }
    else if (el_bms_header_is(line, "#BPM"))
    {
        bms->bpm = atof(value);
    }
    else if (el_bms_header_is(line, "#LNOBJ"))
    {
        p->lnobj = el_bms_id36(value);
    }
    else if (!strncasecmp(line, "#BPM", 4) && el_bms_id36(line + 4) > 0)
    {
        p->bpms[el_bms_id36(line + 4)] = atof(value);
    }
    else if (!strncasecmp(line, "#STOP", 5) && el_bms_id36(line + 5) > 0)
    {
        p->stops[el_bms_id36(line + 5)] = atof(value);
    }
    else if (!strncasecmp(line, "#WAV", 4) && el_bms_id36(line + 4) > 0)
    {
        int id = el_bms_id36(line + 4);

        free(bms->wav[id]);
        bms->wav[id] = strdup(value);
    }
}

void el_bms_parse_line(struct el_bms_parser *p, char *line)
{
    if (el_bms_is_channel(line))
    {
        if (!p->skip)
        {
            channel_parse(p, line);
        }

        return;
    }

    if (el_bms_header_is(line, "#IF"))
    {
        p->skip = atoi(el_bms_header_value(line)) != 1;
        return;
    }

    if (!strncasecmp(line, "#ENDIF", 6))
    {
        p->skip = 0;
        return;
    }

    if (!p->skip)
    {
        header_parse(p, line);
    }
}
