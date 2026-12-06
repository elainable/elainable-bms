// made by Claude

#ifndef EL_GAME_JUDGE_H
#define EL_GAME_JUDGE_H

#include <stddef.h>
#include <stdint.h>

#define EL_GAME_JUDGE_GAUGE_START 20.0
#define EL_GAME_JUDGE_GAUGE_CLEAR 80.0

enum {
    EL_GAME_GAUGE_ASSIST_EASY,
    EL_GAME_GAUGE_EASY,
    EL_GAME_GAUGE_NORMAL,
    EL_GAME_GAUGE_HARD,
    EL_GAME_GAUGE_EX_HARD,
    EL_GAME_GAUGE_HAZARD,
    EL_GAME_GAUGE_COUNT,
};

enum {
    EL_JUDGE_NONE,
    EL_JUDGE_PGREAT,
    EL_JUDGE_GREAT,
    EL_JUDGE_GOOD,
    EL_JUDGE_BAD,
    EL_JUDGE_POOR,
    EL_JUDGE_COUNT,
};

struct el_game_judge_score {
    int     counts[EL_JUDGE_COUNT];
    int     combo;
    int     max_combo;
    int     fast;
    int     slow;
    double  gauge;
    int     last;
    int64_t last_diff;
    int64_t last_frame;
};

struct el_game_judge_hit {
    int64_t         frame;
    float           diff_ms;
    float           gauge;
    unsigned char   judge;
    signed char     lane;
};

struct el_bms;

int         el_game_judge_init(const struct el_bms *bms, int rate);
void        el_game_judge_free(void);
void        el_game_judge_key(int lane, int pressed, int64_t frame);
void        el_game_judge_update(int64_t now);
int         el_game_judge_note(size_t index);
int         el_game_judge_held(size_t index);
const char  *el_game_judge_name(int judge);
int         el_game_judge_clear(void);
int         el_game_judge_failed(void);
const struct el_game_judge_hit *el_game_judge_hits(size_t *count);
int64_t     el_game_judge_length(void);
int         el_game_judge_rate(void);
int         el_game_judge_lane_hit(int lane, int64_t *frame);
void        el_game_judge_gauge_type(int type);
int         el_game_judge_gauge(void);
double      el_game_judge_gauge_border(void);
int         el_game_judge_gauge_survival(int type);
const char  *el_game_judge_gauge_name(int type);
const char  *el_game_judge_gauge_key(int type);
void        el_game_judge_gauge_color(int type, int above, unsigned char rgb[3]);

const struct el_game_judge_score *el_game_judge_score(void);

#endif
