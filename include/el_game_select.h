// made by Claude

#ifndef EL_GAME_SELECT_H
#define EL_GAME_SELECT_H

#include <stddef.h>

#define EL_GAME_SELECT_PLAY 3

void    el_game_select_init(const char *dir);
void    el_game_select_free(void);
int     el_game_select_frame(char *out, size_t size);

#endif
