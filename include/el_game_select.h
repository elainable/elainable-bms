// made by Claude

#ifndef EL_GAME_SELECT_H
#define EL_GAME_SELECT_H

#include <stddef.h>

#define EL_GAME_SELECT_PLAY 3
#define EL_GAME_SELECT_SETTINGS 4

enum {
    EL_GAME_SORT_TITLE,
    EL_GAME_SORT_LEVEL,
    EL_GAME_SORT_ARTIST,
    EL_GAME_SORT_BPM,
    EL_GAME_SORT_CLEAR,
    EL_GAME_SORT_SCORE,
    EL_GAME_SORT_COUNT,
};

void    el_game_select_init(const char (*folders)[512], int count);
void    el_game_select_free(void);
void    el_game_select_sort_set(int mode, int reverse);
void    el_game_select_sort_get(int *mode, int *reverse);
const char *el_game_select_sort_key(int mode);
int     el_game_select_frame(char *out, size_t size);

#endif
