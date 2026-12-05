#ifdef EL_TEST_SOUND

#define _DEFAULT_SOURCE /* kill, usleep */

#include "el_atd.h"
#include "el_linux.h"
#include "el_sound.h"
#include <alsa/asoundlib.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static pid_t reserve_pid = 0;

static int alsa_setup(char *device, size_t size)
{
    char hw[64];
    char card[32];
    char name[16];

    if (el_linux_sound_default_hw(hw, sizeof(hw)) ||
        sscanf(hw, "hw:CARD=%31[^,]", card) != 1)
    {
        return 1;
    }

    snprintf(device, size, "plug%s", hw);
    snprintf(name, sizeof(name), "Audio%d", snd_card_get_index(card));

    fflush(stdout);
    reserve_pid = fork();
    if (reserve_pid == 0)
    {
        freopen("/dev/null", "w", stdout);
        freopen("/dev/null", "w", stderr);
        execlp("pw-reserve", "pw-reserve", "-n", name, "-r", (char *)NULL);
        _exit(127);
    }

    for (int i = 0; i < 60 && reserve_pid > 0; i++)
    {
        snd_pcm_t *pcm;

        if (snd_pcm_open(&pcm, device, SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) == 0)
        {
            snd_pcm_close(pcm);
            printf("alsa setup: %s reserved from PipeWire (%s)\n", device, name);
            return 0;
        }

        usleep(50000);
    }

    return 1;
}

static void alsa_release(void)
{
    if (reserve_pid > 0)
    {
        kill(reserve_pid, SIGTERM);
        waitpid(reserve_pid, NULL, 0);
        reserve_pid = 0;
        printf("alsa setup: returned to PipeWire\n");
    }
}

int main(int argc, char **argv)
{
    printf("ELAINABLE BMS TEST SOUND\n");

    const char *file = NULL;
    int setup = 0;

    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--alsa-setup"))
        {
            setup = 1;
        }
        else if (argv[i][0])
        {
            file = argv[i];
        }
    }

    if (!file)
    {
        printf("please set file argument FILE=something.ogg\n");
        return 1;
    }

    const char *device = getenv("EL_SOUND_DEVICE");
    if (device && device[0])
    {
        el_linux_sound_device_set(device);
    }

    char alsa_device[80];
    if (setup)
    {
        if (alsa_setup(alsa_device, sizeof(alsa_device)))
        {
            printf("alsa setup failed\n");
            alsa_release();
            return 1;
        }
        el_linux_sound_device_set(alsa_device);
    }

    struct el_audio_data data;
    if (el_atd_init(file, &data))
    {
        printf("failed load %s\n", file);
        alsa_release();
        return 1;
    }

    struct el_sound_chunk chunk = {
        .rate = data.rate,
        .channels = data.channels,
        .period = 128,
        .periods = 3,
    };

    if (el_sound_open(&chunk))
    {
        printf("failed open %s\n", el_linux_sound_device_get());
        free(data.samples);
        alsa_release();
        return 1;
    }

    printf("device: %s\n", el_linux_sound_device_get());
    printf("file: %s (%d Hz, %d ch, %.2f s)\n",
           file, data.rate, data.channels, (double)data.frames / data.rate);
    printf("chunk: %u Hz, %u ch, period %lu x %u\n",
           chunk.rate, chunk.channels, chunk.period, chunk.periods);

    el_sound_write(&data);
    el_sound_close();

    printf("done\n");

    free(data.samples);
    alsa_release();

    return 0;
}

#endif
