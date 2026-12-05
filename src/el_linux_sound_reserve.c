#define _DEFAULT_SOURCE

#include "el_debug.h"
#include "el_linux.h"
#include <alsa/asoundlib.h>
#include <signal.h>
#include <stdio.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#define MIX_RATE 48000
#define MIX_CHANNELS 2

static pid_t reserve_pid;

static pid_t reserve_spawn(const char *name)
{
    pid_t parent = getpid();

    fflush(stdout);
    pid_t pid = fork();

    if (pid == 0)
    {
        setpgid(0, 0);
        prctl(PR_SET_PDEATHSIG, SIGTERM);

        if (getppid() != parent)
        {
            _exit(1);
        }

        freopen("/dev/null", "w", stdout);
        freopen("/dev/null", "w", stderr);
        execlp("pw-reserve", "pw-reserve", "-n", name, "-r", (char *)NULL);
        _exit(127);
    }

    if (pid > 0)
    {
        setpgid(pid, pid);
    }

    return pid;
}

static int reserve_ready(const char *device)
{
    snd_pcm_t *pcm;

    if (snd_pcm_open(&pcm, device, SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK))
    {
        return 0;
    }

    snd_pcm_close(pcm);

    return 1;
}

static int reserve_wait(const char *device)
{
    for (int i = 0; i < 60; i++)
    {
        if (waitpid(reserve_pid, NULL, WNOHANG) == reserve_pid)
        {
            reserve_pid = 0;
            return 1;
        }

        if (reserve_ready(device))
        {
            return 0;
        }

        usleep(50000);
    }

    return 1;
}

int el_linux_sound_alsa_setup(void)
{
    char hw[64];
    char card[32];
    char name[16];
    char device[80];

    if (el_linux_sound_default_hw(hw, sizeof(hw)) || sscanf(hw, "hw:CARD=%31[^,]", card) != 1)
    {
        debug_error("alsa setup: default hw not found");
        return 1;
    }

    snprintf(device, sizeof(device), "plug%s", hw);
    snprintf(name, sizeof(name), "Audio%d", snd_card_get_index(card));

    if (el_linux_pipewire_open(MIX_RATE, MIX_CHANNELS))
    {
        debug_warn("alsa setup: pipewire mixing unavailable");
    }

    el_linux_pipewire_default_hold();
    reserve_pid = reserve_spawn(name);

    if (reserve_pid <= 0)
    {
        reserve_pid = 0;
        el_linux_pipewire_close();
        debug_error("alsa setup: fork failed");
        return 1;
    }

    if (reserve_wait(device))
    {
        debug_error("alsa setup: %s not released", device);
        el_linux_sound_alsa_release();
        return 1;
    }

    el_linux_pipewire_default_moved(1);
    el_linux_sound_device_set(device);
    debug_info("alsa setup: %s reserved (%s)", device, name);

    return 0;
}

int el_linux_sound_alsa_active(void)
{
    return reserve_pid > 0;
}

void el_linux_sound_alsa_release(void)
{
    if (reserve_pid > 0)
    {
        el_linux_pipewire_default_hold();

        kill(reserve_pid, SIGTERM);
        waitpid(reserve_pid, NULL, 0);
        reserve_pid = 0;

        el_linux_pipewire_default_moved(0);
        debug_info("alsa setup: released");
    }

    el_linux_pipewire_close();
}
