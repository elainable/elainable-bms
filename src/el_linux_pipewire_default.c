#define _DEFAULT_SOURCE

#include "el_debug.h"
#include "el_linux.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define GAME_SINK "elainable-bms"
#define WAIT_STEP_US 50000
#define WAIT_STEPS 60

static float saved_volume = -1;
static char home_name[256];

static int default_get(char *name)
{
    FILE *p = popen("pw-metadata 0 default.audio.sink 2>/dev/null", "r");
    char line[1024];

    name[0] = '\0';

    if (!p)
    {
        return 1;
    }

    while (fgets(line, sizeof(line), p))
    {
        char *json = strstr(line, "\"name\"");

        if (json)
        {
            sscanf(json, "\"name\" : \"%255[^\"]", name);
        }
    }

    pclose(p);

    return !name[0];
}

static float volume_get(void)
{
    FILE *p = popen("wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null", "r");
    float volume = -1;

    if (!p)
    {
        return -1;
    }

    if (fscanf(p, "Volume: %f", &volume) != 1)
    {
        volume = -1;
    }

    pclose(p);

    return volume;
}

static void volume_set(float volume)
{
    char cmd[128];

    if (volume < 0)
    {
        return;
    }

    snprintf(cmd, sizeof(cmd), "wpctl set-volume @DEFAULT_AUDIO_SINK@ %.3f >/dev/null 2>&1", volume);

    if (system(cmd))
    {
        debug_warn("pipewire: failed set volume %.3f", volume);
    }
}

static void default_set(const char *name)
{
    char cmd[512];

    snprintf(cmd, sizeof(cmd),
             "pw-metadata 0 default.configured.audio.sink '{ \"name\": \"%s\" }' Spa:String:JSON >/dev/null 2>&1",
             name);

    if (system(cmd))
    {
        debug_warn("pipewire: failed set default %s", name);
    }
}

void el_linux_pipewire_default_hold(void)
{
    char name[256];

    saved_volume = volume_get();

    if (!home_name[0] && !default_get(name) && strcmp(name, GAME_SINK))
    {
        snprintf(home_name, sizeof(home_name), "%s", name);
    }
}

void el_linux_pipewire_default_moved(int game)
{
    char name[256];

    if (game)
    {
        default_set(GAME_SINK);
    }
    else if (home_name[0])
    {
        default_set(home_name);
        home_name[0] = '\0';
    }

    for (int i = 0; i < WAIT_STEPS; i++)
    {
        if (!default_get(name) && (strcmp(name, GAME_SINK) == 0) == game)
        {
            volume_set(saved_volume);
            debug_info("pipewire: default output now %s (volume %.2f)", name, saved_volume);
            return;
        }

        usleep(WAIT_STEP_US);
    }

    debug_warn("pipewire: default output did not move (%s)", name);
}

int el_linux_pipewire_default_changed(char *name, size_t size)
{
    char current[256];

    if (default_get(current) || !strcmp(current, GAME_SINK))
    {
        return 0;
    }

    snprintf(name, size, "%s", current);

    return 1;
}

float el_linux_pipewire_default_volume(void)
{
    return volume_get();
}

void el_linux_pipewire_default_follow(const char *name, float volume)
{
    saved_volume = volume;
    snprintf(home_name, sizeof(home_name), "%s", name);
    el_linux_pipewire_default_moved(1);
}
