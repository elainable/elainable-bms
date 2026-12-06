// made by Claude

#ifndef EL_GAME_SFX_H
#define EL_GAME_SFX_H

enum {
    EL_GAME_SFX_MOVE,
    EL_GAME_SFX_GAUGE,
    EL_GAME_SFX_START,
    EL_GAME_SFX_SETTINGS,
    EL_GAME_SFX_COUNT,
};

void    el_game_sfx_init(int rate);
void    el_game_sfx_apply(void);
void    el_game_sfx_volume(int percent);
void    el_game_sfx_play(int id);
void    el_game_sfx_free(void);

#endif
