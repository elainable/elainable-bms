#ifndef EL_LINUX_H
#define EL_LINUX_H

#include "el_audio.h"
#include "el_common.h"
#include "el_input.h"
#include "el_sound.h"
#include <stddef.h>
#include <stdint.h>

typedef EL_VEC(int) el_input_fds;

int el_linux_root_drop(void);

void el_linux_input_fds_free(el_input_fds *fds);

int el_linux_input_events_get(el_input_fds *out);
int el_linux_input_keyboard_get(el_input_fds *out);

int el_linux_input_poll(
    el_input_fds *fds,
    int timeout_ms,
    el_input_event_callback callback,
    void *user
);

void *el_linux_input_worker(void *args);

struct el_linux_sound_device {
    char    id[64];
    char    name[128];
};

typedef EL_VEC(struct el_linux_sound_device) el_linux_sound_devices;

int         el_linux_sound_devices_init(el_linux_sound_devices *out);
int         el_linux_sound_default_hw(char *out, size_t size);
const char* el_linux_sound_device_get(void);
int         el_linux_sound_device_set(const char *id);

int el_linux_sound_chunk_min(const char *id, unsigned int rate, unsigned long *out);
int el_linux_sound_chunk_apply(void *pcm, struct el_sound_chunk *out);

struct el_linux_sound_out {
    void                    *pcm;
    struct el_sound_chunk   chunk;
    unsigned long           underruns;
};

int     el_linux_sound_open(struct el_linux_sound_out *out, struct el_sound_chunk chunk);
int     el_linux_sound_write(struct el_linux_sound_out *out, const struct el_audio_data *data);
void    el_linux_sound_close(struct el_linux_sound_out *out);

int             el_linux_pipewire_open(unsigned int rate, unsigned int channels);
void            el_linux_pipewire_close(void);
unsigned long   el_linux_pipewire_read(float *out, unsigned long n);
void            el_linux_pipewire_write(const int16_t *in, unsigned long n);
void            el_linux_pipewire_default_switch(void);
void            el_linux_pipewire_default_restore(void);

int     el_linux_sound_alsa_setup(void);
void    el_linux_sound_alsa_release(void);
int     el_linux_sound_alsa_active(void);

#endif
