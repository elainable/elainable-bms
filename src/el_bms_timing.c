// made by Claude

#include "el_bms_parser.h"
#include <stdlib.h>

static int event_cmp(const void *a, const void *b)
{
    const struct el_bms_event *x = a;
    const struct el_bms_event *y = b;

    if (x->measure != y->measure)
    {
        return x->measure - y->measure;
    }

    if (x->pos != y->pos)
    {
        return x->pos < y->pos ? -1 : 1;
    }

    return x->kind - y->kind;
}

static void note_add(struct el_bms_parser *p, struct el_bms_note note, int channel, long *open, long *last)
{
    struct el_bms *bms = p->bms;
    int lane = note.lane;

    if (channel > 50)
    {
        if (open[lane] >= 0)
        {
            bms->notes.ptr[open[lane]].end = note.frame;
            open[lane] = -1;
            return;
        }

        open[lane] = (long)bms->notes.len;
    }
    else if (p->lnobj > 0 && note.wav == p->lnobj && last[lane] >= 0)
    {
        bms->notes.ptr[last[lane]].end = note.frame;
        last[lane] = -1;
        return;
    }

    last[lane] = channel > 50 ? -1 : (long)bms->notes.len;
    el_vec_push(&bms->notes, note);
}

void el_bms_timing(struct el_bms_parser *p, int rate)
{
    long open[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
    long last[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };

    struct el_bms *bms = p->bms;
    double measure_beat[EL_BMS_MEASURE_MAX];
    double beat = 0;

    for (int m = 0; m < EL_BMS_MEASURE_MAX; m++)
    {
        measure_beat[m] = beat;
        beat += 4 * p->length[m];
    }

    qsort(p->events.ptr, p->events.len, sizeof(*p->events.ptr), event_cmp);

    double bpm = bms->bpm;
    double last_beat = 0;
    double sec = 0;

    for (size_t i = 0; i < p->events.len; i++)
    {
        struct el_bms_event *e = &p->events.ptr[i];
        double b = measure_beat[e->measure] + e->pos * 4 * p->length[e->measure];

        sec += (b - last_beat) * 60 / bpm;
        last_beat = b;

        if (e->kind == EL_BMS_EVENT_BPM)
        {
            bpm = e->value;
            continue;
        }

        if (e->kind == EL_BMS_EVENT_STOP)
        {
            sec += e->value / 48 * 60 / bpm;
            continue;
        }

        int64_t frame = (int64_t)(sec * rate + 0.5);
        struct el_bms_note note = {
            .frame = frame,
            .end = frame,
            .lane = el_bms_lane(e->channel),
            .wav = (int)e->value,
        };

        if (e->channel == 1)
        {
            el_vec_push(&bms->bgm, note);
        }
        else
        {
            note_add(p, note, e->channel, open, last);
        }
    }
}
