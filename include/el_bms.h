// made by Claude

#ifndef EL_BMS_H
#define EL_BMS_H

#include "el_lib_vec.h"
#include <stdint.h>

#define EL_BMS_ID_MAX 1296

struct el_bms_note {
    int64_t frame;
    int64_t end;
    int     lane;
    int     wav;
};

typedef EL_LIB_VEC(struct el_bms_note) el_bms_notes;

struct el_bms {
    char            title[256];
    char            artist[256];
    double          bpm;
    char            *wav[EL_BMS_ID_MAX];
    el_bms_notes    notes;
    el_bms_notes    bgm;
};

struct el_bms_header {
    char    path[512];
    char    title[256];
    char    artist[256];
    char    genre[128];
    double  bpm;
    int     level;
    int     difficulty;
};

typedef EL_LIB_VEC(struct el_bms_header) el_bms_headers;

int     el_bms_header_read(const char *path, struct el_bms_header *out);

int     el_bms_library_start(const char *dir);
size_t  el_bms_library_count(void);
int     el_bms_library_get(size_t index, struct el_bms_header *out);
int     el_bms_library_done(void);
void    el_bms_library_free(void);

int     el_bms_init(const char *path, int rate, struct el_bms *out);
void    el_bms_free(struct el_bms *bms);

#endif
