// made by Claude

#ifndef EL_GAME_BGA_H
#define EL_GAME_BGA_H

#include <raylib.h>
#include <stdint.h>

int     el_game_bga_start(const char *bms_path, int rate);
int     el_game_bga_step(void);
int     el_game_bga_ready(void);
float   el_game_bga_progress(void);
int     el_game_bga_active(void);
void    el_game_bga_draw(int64_t now, Rectangle area, int poor);
void    el_game_bga_free(void);

#endif
