// made by Claude

#ifndef EL_GAME_TEXT_H
#define EL_GAME_TEXT_H

#include <stddef.h>

int     el_game_text_is_utf8(const char *s);
void    el_game_text_utf8(char *s, size_t size);

#endif
