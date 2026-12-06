#ifndef EL_SYS_SOUND_H
#define EL_SYS_SOUND_H

#include "el_system_audio.h"

struct el_sys_sound_chunk {
    unsigned int    rate;
    unsigned int    channels;
    unsigned long   period;
    unsigned int    periods;
};

int     el_sys_sound_open(struct el_sys_sound_chunk *chunk);
int     el_sys_sound_write(const struct el_sys_audio_data *data);
void    el_sys_sound_close(void);

#endif
