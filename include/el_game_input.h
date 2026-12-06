// made by Claude

#ifndef EL_GAME_INPUT_H
#define EL_GAME_INPUT_H

enum {
    EL_GAME_INPUT_EVDEV,
    EL_GAME_INPUT_WINDOW,
};

void        el_game_input_mode_set(int mode);
int         el_game_input_mode(void);
const char  *el_game_input_mode_name(int mode);
int         el_game_input_mode_parse(const char *name);
void        el_game_input_window_poll(void);

#endif
