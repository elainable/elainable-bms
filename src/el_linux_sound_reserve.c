#define _DEFAULT_SOURCE

#include "el_debug.h"
#include "el_linux.h"
#include "el_linux_snd.h"
#include <signal.h>
#include <stdio.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#define MIX_RATE 48000
#define MIX_CHANNELS 2

static pid_t reserve_pid;
static char reserve_device[80];
static char reserve_name[16];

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
    return el_linux_snd_probe(device);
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

int el_linux_sound_alsa_target(char *device, size_t device_size, char *name, size_t name_size)
{
    char hw[64];
    char card[32];

    if (el_linux_sound_default_hw(hw, sizeof(hw)) || sscanf(hw, "hw:CARD=%31[^,]", card) != 1)
    {
        return 1;
    }

    snprintf(device, device_size, "plug%s", hw);
    snprintf(name, name_size, "Audio%d", el_linux_snd_card_index(card));

    return 0;
}

static void reserve_stop(void)
{
    if (reserve_pid > 0)
    {
        kill(reserve_pid, SIGTERM);
        waitpid(reserve_pid, NULL, 0);
        reserve_pid = 0;
    }
}

static int reserve_take(const char *device, const char *name)
{
    reserve_pid = reserve_spawn(name);

    if (reserve_pid <= 0)
    {
        reserve_pid = 0;
        return 1;
    }

    if (reserve_wait(device))
    {
        reserve_stop();
        return 1;
    }

    snprintf(reserve_device, sizeof(reserve_device), "%s", device);
    snprintf(reserve_name, sizeof(reserve_name), "%s", name);
    el_linux_sound_device_set(device);

    return 0;
}

int el_linux_sound_alsa_follow(const char *device, const char *name)
{
    char old_device[80];
    char old_name[16];

    snprintf(old_device, sizeof(old_device), "%s", reserve_device);
    snprintf(old_name, sizeof(old_name), "%s", reserve_name);
    reserve_stop();

    if (!reserve_take(device, name))
    {
        debug_info("alsa follow: %s reserved (%s)", device, name);
        return 0;
    }

    debug_error("alsa follow: %s not released, back to %s", device, old_device);

    if (old_device[0] && reserve_take(old_device, old_name))
    {
        debug_error("alsa follow: %s lost", old_device);
    }

    return 1;
}

int el_linux_sound_alsa_setup(void)
{
    char name[16];
    char device[80];

    if (el_linux_sound_alsa_target(device, sizeof(device), name, sizeof(name)))
    {
        debug_error("alsa setup: default hw not found");
        return 1;
    }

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

    snprintf(reserve_device, sizeof(reserve_device), "%s", device);
    snprintf(reserve_name, sizeof(reserve_name), "%s", name);
    el_linux_sound_device_set(device);
    debug_info("alsa setup: %s reserved (%s)", device, name);

    return 0;
}

int el_linux_sound_alsa_active(void)
{
    return reserve_pid > 0;
}

int el_linux_sound_alsa_card(char *out, size_t size)
{
    char card[32];

    if (reserve_pid <= 0 || sscanf(reserve_device, "plughw:CARD=%31[^,]", card) != 1)
    {
        return 1;
    }

    snprintf(out, size, "%s", card);

    return 0;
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
