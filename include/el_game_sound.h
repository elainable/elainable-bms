// made by Claude

#ifndef EL_GAME_SOUND_H
#define EL_GAME_SOUND_H

#include "el_system_audio.h"
#include "el_bms.h"
#include "el_lib_async.h"

struct el_game_sound {
    struct el_sys_audio_data    *wav[EL_BMS_ID_MAX];
    el_lib_async_atomic     ready[EL_BMS_ID_MAX];
    int                     order[EL_BMS_ID_MAX];
    int                     count;
    int                     window;
    const struct el_bms     *bms;
    char                    dir[512];
    int                     rate;
    struct el_lib_async     task;
    int                     running;
    el_lib_async_atomic     cancel;
    el_lib_async_atomic     loaded;
};

int     el_game_sound_start(struct el_game_sound *sound, const struct el_bms *bms, const char *bms_path, int rate);
int     el_game_sound_ready(struct el_game_sound *sound);
int     el_game_sound_done(struct el_game_sound *sound);
void    el_game_sound_free(struct el_game_sound *sound);
float   el_game_sound_progress(void);
void    el_game_sound_cache_free(void);
void    el_game_sound_volume(int percent);

struct el_sys_audio_data *el_game_sound_get(struct el_game_sound *sound, int id);

#endif
