#include "el_system_sound.h"
#include "el_linux.h"
#include <string.h>

static struct el_linux_sound_out out;
static int pipewire;

int el_sys_sound_open(struct el_sys_sound_chunk *chunk)
{
    pipewire = !el_linux_sound_alsa_active() && !strcmp(el_linux_sound_device_get(), "default");

    if (pipewire)
    {
        return el_linux_sound_pipewire_open(chunk);
    }

    if (el_linux_sound_open(&out, *chunk))
    {
        return 1;
    }

    *chunk = out.chunk;

    return 0;
}

int el_sys_sound_write(const struct el_sys_audio_data *data)
{
    if (pipewire)
    {
        return el_linux_sound_pipewire_write(data);
    }

    return el_linux_sound_write(&out, data);
}

void el_sys_sound_close(void)
{
    if (pipewire)
    {
        el_linux_sound_pipewire_close();
        return;
    }

    el_linux_sound_close(&out);
}
