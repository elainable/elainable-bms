#define _DEFAULT_SOURCE

#include "el_debug.h"
#include "el_linux.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GAME_SINK "elainable-bms"

static char saved[256];

static int default_get(char *name)
{
    FILE *p = popen("pw-metadata 0 default.configured.audio.sink 2>/dev/null", "r");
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

static int default_history(char *name)
{
    const char *state = getenv("XDG_STATE_HOME");
    const char *home = getenv("HOME");
    char path[512];
    char line[1024];

    if (state && state[0])
    {
        snprintf(path, sizeof(path), "%s/wireplumber/default-nodes", state);
    }
    else
    {
        snprintf(path, sizeof(path), "%s/.local/state/wireplumber/default-nodes", home ? home : "");
    }

    FILE *f = fopen(path, "r");
    if (!f)
    {
        return 1;
    }

    name[0] = '\0';

    while (!name[0] && fgets(line, sizeof(line), f))
    {
        if (strncmp(line, "default.configured.audio.sink", 29))
        {
            continue;
        }

        if (sscanf(line, "%*[^=]=%255[^\n]", name) == 1 && !strcmp(name, GAME_SINK))
        {
            name[0] = '\0';
        }
    }

    fclose(f);

    return !name[0];
}

void el_linux_pipewire_default_switch(void)
{
    if (!strcmp(el_linux_sound_device_get(), "default") || default_get(saved))
    {
        return;
    }

    if (!strcmp(saved, GAME_SINK) && default_history(saved))
    {
        debug_warn("pipewire: previous default output unknown, not switching");
        return;
    }

    default_set(GAME_SINK);
    debug_info("pipewire: default output switched, was %s", saved);
}

void el_linux_pipewire_default_restore(void)
{
    if (!saved[0])
    {
        return;
    }

    default_set(saved);
    debug_info("pipewire: default output restored %s", saved);
    saved[0] = '\0';
}
