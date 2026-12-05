// made by Claude

#ifndef EL_BMS_PARSER_H
#define EL_BMS_PARSER_H

#include "el_bms.h"

#define EL_BMS_MEASURE_MAX 1000

enum {
    EL_BMS_EVENT_BPM,
    EL_BMS_EVENT_NOTE,
    EL_BMS_EVENT_STOP,
};

struct el_bms_event {
    int     measure;
    double  pos;
    int     kind;
    int     channel;
    double  value;
};

typedef EL_VEC(struct el_bms_event) el_bms_events;

struct el_bms_parser {
    struct el_bms   *bms;
    el_bms_events   events;
    double          length[EL_BMS_MEASURE_MAX];
    double          bpms[EL_BMS_ID_MAX];
    double          stops[EL_BMS_ID_MAX];
    int             lnobj;
    int             skip;
};

int     el_bms_id36(const char *s);
int     el_bms_id16(const char *s);
int     el_bms_lane(int channel);

void    el_bms_parse_line(struct el_bms_parser *p, char *line);
void    el_bms_timing(struct el_bms_parser *p, int rate);

#endif
