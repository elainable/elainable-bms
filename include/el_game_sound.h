// made by Claude

#ifndef EL_GAME_SOUND_H
#define EL_GAME_SOUND_H

#include "el_audio.h"
#include "el_bms.h"

struct el_game_sound {
    struct el_audio_data    *wav[EL_BMS_ID_MAX];
};

int     el_game_sound_init(struct el_game_sound *out, const struct el_bms *bms, const char *bms_path, int rate);
void    el_game_sound_free(struct el_game_sound *sound);
float   el_game_sound_progress(void);

#endif
