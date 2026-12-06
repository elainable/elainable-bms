// made by Claude

#ifndef EL_GAME_PLAY_H
#define EL_GAME_PLAY_H

#include <stdint.h>

struct el_bms;

int     el_game_play_init(const char *path, int rate);
int     el_game_play_load_start(const char *path, int rate);
int     el_game_play_load_done(void);
int     el_game_play_load_wait(void);
void    el_game_play_free(void);
void    el_game_play_start(int64_t delay);
void    el_game_play_offset(int ms);
void    el_game_play_key(int lane, int pressed, long long time_us);
int64_t el_game_play_update(void);
int     el_game_play_finished(int64_t now);

const struct el_bms *el_game_play_chart(void);

#endif
