#include "el_sound.h"
#include "el_linux.h"

static struct el_linux_sound_out out;

int el_sound_open(struct el_sound_chunk *chunk)
{
    if (el_linux_sound_open(&out, *chunk))
    {
        return 1;
    }

    *chunk = out.chunk;

    return 0;
}

int el_sound_write(const struct el_audio_data *data)
{
    return el_linux_sound_write(&out, data);
}

void el_sound_close(void)
{
    el_linux_sound_close(&out);
}
