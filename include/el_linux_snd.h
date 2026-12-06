#ifndef EL_LINUX_SND_H
#define EL_LINUX_SND_H

#include <stdint.h>

struct el_linux_snd_device {
    const char  *card_id;
    const char  *card_name;
    const char  *pcm_name;
    int         device;
};

typedef void (*el_linux_snd_device_fn)(const struct el_linux_snd_device *device, void *user);

int     el_linux_snd_open(void **pcm, const char *id, int nonblock);
void    el_linux_snd_close(void *pcm, int drain);
int     el_linux_snd_probe(const char *id);
int     el_linux_snd_write(void *pcm, const int16_t *samples, long frames, unsigned int channels, unsigned long *underruns);
int     el_linux_snd_card_index(const char *card);

int     el_linux_snd_hw_min(void *pcm, unsigned int rate, unsigned int channels, unsigned long *min);
int     el_linux_snd_hw_apply(void *pcm, unsigned int *rate, unsigned int *channels, unsigned long *period, unsigned int *periods);

void    el_linux_snd_devices(el_linux_snd_device_fn fn, void *user);

int     el_linux_snd_mixer_open(void **mixer, const char *card);
void    el_linux_snd_mixer_gain(void *mixer, int gain);
void    el_linux_snd_mixer_close(void *mixer);

#endif
