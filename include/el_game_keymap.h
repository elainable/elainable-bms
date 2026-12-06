// made by Claude

#ifndef EL_GAME_KEYMAP_H
#define EL_GAME_KEYMAP_H

#define EL_GAME_KEYMAP_LANES 8
#define EL_GAME_KEYMAP_SLOTS 9
#define EL_GAME_KEYMAP_SCRATCH_SUB 8

int         el_game_keymap_lane(int code);
int         el_game_keymap_hold(int code, int pressed);
int         el_game_keymap_set(int slot, const char *name);
int         el_game_keymap_set_code(int slot, int code);
int         el_game_keymap_code(const char *name);
const char  *el_game_keymap_code_name(int code);
const char  *el_game_keymap_name(int slot);

#endif
