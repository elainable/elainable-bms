#ifndef EL_LINUX_SOUND_H
#define EL_LINUX_SOUND_H

#include "el_system_audio.h"
#include "el_lib_vec.h"
#include "el_system_sound.h"
#include <stddef.h>
#include <stdint.h>

struct el_linux_sound_device {
    char    id[64];
    char    name[128];
};

typedef EL_LIB_VEC(struct el_linux_sound_device) el_linux_sound_devices;

int         el_linux_sound_devices_init(el_linux_sound_devices *out);
int         el_linux_sound_default_hw(char *out, size_t size);
const char  *el_linux_sound_device_get(void);
int         el_linux_sound_device_set(const char *id);

int     el_linux_sound_chunk_min(const char *id, unsigned int rate, unsigned long *out);
int     el_linux_sound_chunk_apply(void *pcm, struct el_sys_sound_chunk *out);

struct el_linux_sound_out {
    void                    *pcm;
    struct el_sys_sound_chunk   chunk;
    unsigned long           underruns;
};

int     el_linux_sound_open(struct el_linux_sound_out *out, struct el_sys_sound_chunk chunk);
int     el_linux_sound_write(struct el_linux_sound_out *out, const struct el_sys_audio_data *data);
void    el_linux_sound_close(struct el_linux_sound_out *out);

int     el_linux_sound_pipewire_open(struct el_sys_sound_chunk *chunk);
int     el_linux_sound_pipewire_write(const struct el_sys_audio_data *data);
void    el_linux_sound_pipewire_close(void);

int     el_linux_sound_alsa_setup(void);
void    el_linux_sound_alsa_release(void);
int     el_linux_sound_alsa_active(void);
int     el_linux_sound_alsa_target(char *device, size_t device_size, char *name, size_t name_size);
int     el_linux_sound_alsa_follow(const char *device, const char *name);
int     el_linux_sound_alsa_card(char *out, size_t size);

int             el_linux_pipewire_open(unsigned int rate, unsigned int channels);
void            el_linux_pipewire_close(void);
unsigned long   el_linux_pipewire_read(float *out, unsigned long n);
void            el_linux_pipewire_write(const int16_t *in, unsigned long n);
int             el_linux_pipewire_gain(void);
void            el_linux_pipewire_default_hold(void);
void            el_linux_pipewire_default_moved(int game);
int             el_linux_pipewire_default_changed(char *name, size_t size);
float           el_linux_pipewire_default_volume(void);
void            el_linux_pipewire_default_follow(const char *name, float volume);

#endif
