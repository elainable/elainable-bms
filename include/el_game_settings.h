// made by Claude

#ifndef EL_GAME_SETTINGS_H
#define EL_GAME_SETTINGS_H

#include "el_game_config.h"

void    el_game_settings_open(struct el_game_config *config);
int     el_game_settings_frame(void);
int     el_game_settings_capture(int code, int pressed);

#endif
