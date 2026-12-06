// made by Claude

#ifndef EL_GAME_CONFIG_H
#define EL_GAME_CONFIG_H

#include "el_game_keymap.h"

#define EL_GAME_CONFIG_FOLDERS 8

enum {
    EL_GAME_FPS_VSYNC,
    EL_GAME_FPS_MONITOR,
    EL_GAME_FPS_120,
    EL_GAME_FPS_144,
    EL_GAME_FPS_240,
    EL_GAME_FPS_UNLIMITED,
    EL_GAME_FPS_COUNT,
};

struct el_game_config {
    int     offset_ms;
    int     scroll_speed;
    int     fullscreen;
    int     exclusive;
    int     input;
    int     gauge;
    int     sort;
    int     sort_reverse;
    int     fps;
    int     sharp;
    int     show_fps;
    int     volume_master;
    int     volume_music;
    int     volume_sfx;
    char    skin[64];
    int     folder_count;
    char    folders[EL_GAME_CONFIG_FOLDERS][512];
    char    keys[EL_GAME_KEYMAP_SLOTS][32];
};

void        el_game_config_default(struct el_game_config *config);
int         el_game_config_load(struct el_game_config *config);
int         el_game_config_save(const struct el_game_config *config);
void        el_game_config_apply(const struct el_game_config *config);
const char  *el_game_config_path(void);
void        el_game_config_own(const char *path);
const char  *el_game_config_home(void);
const char  *el_game_config_fps_name(int fps);
int         el_game_config_folder_add(struct el_game_config *config, const char *path);
void        el_game_config_folder_remove(struct el_game_config *config, int index);

#endif
