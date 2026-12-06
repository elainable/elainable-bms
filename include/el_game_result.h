// made by Claude

#ifndef EL_GAME_RESULT_H
#define EL_GAME_RESULT_H

#include "el_game_judge.h"
#include "el_game_record.h"

#define EL_GAME_RESULT_BINS 61
#define EL_GAME_RESULT_BIN_MS 5
#define EL_GAME_RESULT_TIMELINE 160
#define EL_GAME_RESULT_LANES 8

struct el_game_result_stats {
    int     hits;
    int     hist[EL_GAME_RESULT_BINS];
    float   mean_ms;
    float   stddev_ms;
    int     early;
    int     late;
    int     lane_notes[EL_GAME_RESULT_LANES];
    int     lane_pgreat[EL_GAME_RESULT_LANES];
    int     lane_miss[EL_GAME_RESULT_LANES];
    float   lane_mean_ms[EL_GAME_RESULT_LANES];
    unsigned char timeline_judge[EL_GAME_RESULT_TIMELINE];
    float   timeline_gauge[EL_GAME_RESULT_TIMELINE];
    double  border;
};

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
    struct el_game_result_stats stats;
};

void        el_game_result_make(struct el_game_result *out, const char *title, const char *artist, int notes);
const char  *el_game_result_rank(const struct el_game_result *result);
int         el_game_result_lamp(const struct el_game_result *result);
void        el_game_result_record(struct el_game_result *result, const char *file);
int         el_game_result_frame(const struct el_game_result *result);

#endif
