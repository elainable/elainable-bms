#ifndef EL_SOUND_H
#define EL_SOUND_H

#include "el_audio.h"

struct el_sound_chunk {
    unsigned int    rate;
    unsigned int    channels;
    unsigned long   period;
    unsigned int    periods;
};

int     el_sound_open(struct el_sound_chunk *chunk);
int     el_sound_write(const struct el_audio_data *data);
void    el_sound_close(void);

#endif
