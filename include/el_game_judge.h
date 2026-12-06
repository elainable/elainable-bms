// made by Claude

#ifndef EL_GAME_JUDGE_H
#define EL_GAME_JUDGE_H

#include <stddef.h>
#include <stdint.h>

#define EL_GAME_JUDGE_GAUGE_START 20.0
#define EL_GAME_JUDGE_GAUGE_CLEAR 80.0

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

struct el_bms;

int         el_game_judge_init(const struct el_bms *bms, int rate);
void        el_game_judge_free(void);
void        el_game_judge_key(int lane, int pressed, int64_t frame);
void        el_game_judge_update(int64_t now);
int         el_game_judge_note(size_t index);
int         el_game_judge_held(size_t index);
const char  *el_game_judge_name(int judge);
int         el_game_judge_clear(void);

const struct el_game_judge_score *el_game_judge_score(void);

#endif
