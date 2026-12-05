// made by Claude

#ifndef EL_BMS_H
#define EL_BMS_H

#include "el_common.h"
#include <stdint.h>

#define EL_BMS_ID_MAX 1296

struct el_bms_note {
    int64_t frame;
    int64_t end;
    int     lane;
    int     wav;
};

typedef EL_VEC(struct el_bms_note) el_bms_notes;

struct el_bms {
    char            title[256];
    char            artist[256];
    double          bpm;
    char            *wav[EL_BMS_ID_MAX];
    el_bms_notes    notes;
    el_bms_notes    bgm;
};

int     el_bms_init(const char *path, int rate, struct el_bms *out);
void    el_bms_free(struct el_bms *bms);

#endif
