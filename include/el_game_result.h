// made by Claude

#ifndef EL_GAME_RESULT_H
#define EL_GAME_RESULT_H

#include "el_game_judge.h"
#include "el_game_record.h"

struct el_game_result {
    char    title[256];
    char    artist[256];
    int     counts[EL_JUDGE_COUNT];
    int     notes;
    int     max_combo;
    int     fast;
    int     slow;
    int     ex;
    int     clear;
    int     full_combo;
    int     gauge_type;
    double  gauge;
    int     lamp;
    int     recorded;
    struct el_game_record_news news;
};

void        el_game_result_make(struct el_game_result *out, const char *title, const char *artist, int notes);
const char  *el_game_result_rank(const struct el_game_result *result);
int         el_game_result_lamp(const struct el_game_result *result);
void        el_game_result_record(struct el_game_result *result, const char *file);
int         el_game_result_frame(const struct el_game_result *result);

#endif
