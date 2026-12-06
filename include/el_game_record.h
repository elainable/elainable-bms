// made by Claude

#ifndef EL_GAME_RECORD_H
#define EL_GAME_RECORD_H

#include <stdint.h>

enum {
    EL_GAME_LAMP_NONE,
    EL_GAME_LAMP_FAILED,
    EL_GAME_LAMP_ASSIST,
    EL_GAME_LAMP_EASY,
    EL_GAME_LAMP_CLEAR,
    EL_GAME_LAMP_HARD,
    EL_GAME_LAMP_EX_HARD,
    EL_GAME_LAMP_HAZARD,
    EL_GAME_LAMP_FULL_COMBO,
    EL_GAME_LAMP_COUNT,
};

struct el_game_record {
    uint64_t    hash;
    int         ex;
    int         max_ex;
    int         lamp;
    int         max_combo;
    int         misses;
    int         plays;
};

struct el_game_record_news {
    int     played_before;
    int     new_ex;
    int     new_lamp;
    int     new_combo;
    int     new_misses;
    int     old_ex;
    int     old_lamp;
    int     old_misses;
};

int                             el_game_record_load(void);
void                            el_game_record_free(void);
uint64_t                        el_game_record_hash(const char *path);
const struct el_game_record     *el_game_record_get(uint64_t hash);
int                             el_game_record_submit(const struct el_game_record *play, struct el_game_record_news *news);
const char                      *el_game_record_lamp_name(int lamp);
void                            el_game_record_lamp_color(int lamp, unsigned char rgb[3]);

#endif
