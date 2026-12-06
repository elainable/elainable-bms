// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_config.h"
#include "el_debug.h"
#include "el_game_gui.h"
#include "el_game_input.h"
#include "el_game_judge.h"
#include "el_game_select.h"
#include "el_game_sfx.h"
#include "el_game_sound.h"
#include "el_game_skin.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

#define DEFAULT_SPEED 800
#define DEFAULT_SONGS "tests/assets"
#define VOLUME_MAX 100

static const char *default_keys[EL_GAME_KEYMAP_SLOTS] = {
    "LEFTSHIFT", "S", "D", "F", "SPACE", "J", "K", "L", "LEFTCTRL",
};

static const char *fps_names[EL_GAME_FPS_COUNT] = {
    "vsync", "monitor", "120", "144", "240", "unlimited",
};

static char config_path[512];
static int folders_loaded;

static uid_t user_uid(void)
{
    const char *sudo = getenv("SUDO_UID");

    return getuid() == 0 && sudo && sudo[0] ? (uid_t)strtoul(sudo, NULL, 10) : getuid();
}

static gid_t user_gid(void)
{
    const char *sudo = getenv("SUDO_GID");

    return getuid() == 0 && sudo && sudo[0] ? (gid_t)strtoul(sudo, NULL, 10) : getgid();
}

static void user_own(const char *path)
{
    if (geteuid() == 0 && chown(path, user_uid(), user_gid()))
    {
        debug_warn("config: can not chown %s", path);
    }
}

static void dir_make(const char *path)
{
    char dir[512];

    snprintf(dir, sizeof(dir), "%s", path);

    for (char *p = dir + 1; *p; p++)
    {
        if (*p == '/')
        {
            *p = '\0';

            if (!mkdir(dir, 0755))
            {
                user_own(dir);
            }

            *p = '/';
        }
    }
}

const char *el_game_config_home(void)
{
    struct passwd *pw = getpwuid(user_uid());
    const char *home = pw ? pw->pw_dir : getenv("HOME");

    return home ? home : "/";
}

void el_game_config_own(const char *path)
{
    user_own(path);
}

const char *el_game_config_path(void)
{
    const char *xdg = getenv("XDG_CONFIG_HOME");
    struct passwd *pw = getpwuid(user_uid());
    const char *home = pw ? pw->pw_dir : getenv("HOME");

    if (!config_path[0])
    {
        if (xdg && xdg[0])
        {
            snprintf(config_path, sizeof(config_path), "%s/elainable-bms/config", xdg);
        }
        else
        {
            snprintf(config_path, sizeof(config_path), "%s/.config/elainable-bms/config", home ? home : ".");
        }
    }

    return config_path;
}

void el_game_config_default(struct el_game_config *config)
{
    memset(config, 0, sizeof(*config));
    config->scroll_speed = DEFAULT_SPEED;
    config->exclusive = 1;
    config->gauge = EL_GAME_GAUGE_NORMAL;
    config->fps = EL_GAME_FPS_MONITOR;
    config->volume_master = VOLUME_MAX;
    config->volume_music = VOLUME_MAX;
    config->volume_sfx = VOLUME_MAX;
    snprintf(config->skin, sizeof(config->skin), "%s", EL_GAME_SKIN_BUILTIN);
    config->folder_count = 1;
    snprintf(config->folders[0], sizeof(config->folders[0]), "%s", DEFAULT_SONGS);

    for (int i = 0; i < EL_GAME_KEYMAP_SLOTS; i++)
    {
        snprintf(config->keys[i], sizeof(config->keys[i]), "%s", default_keys[i]);
    }
}

static char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s))
    {
        s++;
    }

    end = s + strlen(s);

    while (end > s && isspace((unsigned char)end[-1]))
    {
        *--end = '\0';
    }

    return s;
}

static int volume_parse(const char *value)
{
    int v = atoi(value);

    return v < 0 ? 0 : v > VOLUME_MAX ? VOLUME_MAX : v;
}

static void config_set(struct el_game_config *config, const char *key, const char *value)
{
    int lane;

    if (!strcmp(key, "offset"))
    {
        config->offset_ms = atoi(value);
    }
    else if (!strcmp(key, "scroll_speed"))
    {
        config->scroll_speed = atoi(value);
    }
    else if (!strcmp(key, "input"))
    {
        config->input = el_game_input_mode_parse(value);
    }
    else if (!strcmp(key, "fullscreen"))
    {
        config->fullscreen = atoi(value) != 0;
    }
    else if (!strcmp(key, "sort"))
    {
        for (int i = 0; i < EL_GAME_SORT_COUNT; i++)
        {
            if (!strcmp(value, el_game_select_sort_key(i)))
            {
                config->sort = i;
            }
        }
    }
    else if (!strcmp(key, "sort.reverse"))
    {
        config->sort_reverse = atoi(value) != 0;
    }
    else if (!strcmp(key, "gauge"))
    {
        for (int i = 0; i < EL_GAME_GAUGE_COUNT; i++)
        {
            if (!strcmp(value, el_game_judge_gauge_key(i)))
            {
                config->gauge = i;
            }
        }
    }
    else if (!strcmp(key, "audio"))
    {
        config->exclusive = strcmp(value, "shared") != 0;
    }
    else if (!strcmp(key, "songs"))
    {
        if (!folders_loaded)
        {
            config->folder_count = 0;
            folders_loaded = 1;
        }

        el_game_config_folder_add(config, value);
    }
    else if (!strcmp(key, "fps"))
    {
        for (int i = 0; i < EL_GAME_FPS_COUNT; i++)
        {
            if (!strcmp(value, fps_names[i]))
            {
                config->fps = i;
            }
        }
    }
    else if (!strcmp(key, "scaling"))
    {
        config->sharp = !strcmp(value, "sharp");
    }
    else if (!strcmp(key, "skin"))
    {
        snprintf(config->skin, sizeof(config->skin), "%s", value);
    }
    else if (!strcmp(key, "show_fps"))
    {
        config->show_fps = atoi(value) != 0;
    }
    else if (!strcmp(key, "volume.master"))
    {
        config->volume_master = volume_parse(value);
    }
    else if (!strcmp(key, "volume.music"))
    {
        config->volume_music = volume_parse(value);
    }
    else if (!strcmp(key, "volume.sfx"))
    {
        config->volume_sfx = volume_parse(value);
    }
    else if (!strcmp(key, "key.scratch2"))
    {
        snprintf(config->keys[EL_GAME_KEYMAP_SCRATCH_SUB], sizeof(config->keys[0]), "%s", value);
    }
    else if (sscanf(key, "key.%d", &lane) == 1 && lane >= 0 && lane < EL_GAME_KEYMAP_LANES)
    {
        snprintf(config->keys[lane], sizeof(config->keys[lane]), "%s", value);
    }
    else
    {
        debug_warn("config: unknown key %s", key);
    }
}

int el_game_config_load(struct el_game_config *config)
{
    const char *path = el_game_config_path();
    FILE *f = fopen(path, "r");
    char line[1024];

    el_game_config_default(config);
    folders_loaded = 0;

    if (!f)
    {
        debug_info("config: %s not found, writing defaults", path);
        return el_game_config_save(config);
    }

    while (fgets(line, sizeof(line), f))
    {
        char *s = trim(line);
        char *eq = strchr(s, '=');

        if (!s[0] || s[0] == '#' || !eq)
        {
            continue;
        }

        *eq = '\0';
        config_set(config, trim(s), trim(eq + 1));
    }

    fclose(f);
    debug_info("config: loaded %s", path);

    return 0;
}

int el_game_config_save(const struct el_game_config *config)
{
    const char *path = el_game_config_path();
    FILE *f;

    dir_make(path);
    f = fopen(path, "w");

    if (!f)
    {
        debug_warn("config: can not write %s", path);
        return 1;
    }

    fprintf(f, "# elainable-bms config\n\n");
    fprintf(f, "offset = %d\n", config->offset_ms);
    fprintf(f, "scroll_speed = %d\n", config->scroll_speed);
    fprintf(f, "fullscreen = %d\n", config->fullscreen);
    fprintf(f, "audio = %s\n", config->exclusive ? "exclusive" : "shared");
    fprintf(f, "input = %s\n", el_game_input_mode_name(config->input));
    fprintf(f, "gauge = %s\n", el_game_judge_gauge_key(config->gauge));
    fprintf(f, "sort = %s\n", el_game_select_sort_key(config->sort));
    fprintf(f, "sort.reverse = %d\n", config->sort_reverse);
    fprintf(f, "fps = %s\n", fps_names[config->fps]);
    fprintf(f, "scaling = %s\n", config->sharp ? "sharp" : "smooth");
    fprintf(f, "show_fps = %d\n", config->show_fps);
    fprintf(f, "volume.master = %d\n", config->volume_master);
    fprintf(f, "volume.music = %d\n", config->volume_music);
    fprintf(f, "volume.sfx = %d\n", config->volume_sfx);
    fprintf(f, "skin = %s\n\n", config->skin);

    for (int i = 0; i < config->folder_count; i++)
    {
        fprintf(f, "songs = %s\n", config->folders[i]);
    }

    fprintf(f, "\n");

    for (int i = 0; i < EL_GAME_KEYMAP_LANES; i++)
    {
        fprintf(f, "key.%d = %s\n", i, config->keys[i]);
    }

    fprintf(f, "key.scratch2 = %s\n", config->keys[EL_GAME_KEYMAP_SCRATCH_SUB]);

    fclose(f);
    user_own(path);

    return 0;
}

void el_game_config_apply(const struct el_game_config *config)
{
    for (int i = 0; i < EL_GAME_KEYMAP_SLOTS; i++)
    {
        if (el_game_keymap_set(i, config->keys[i]))
        {
            debug_warn("config: unknown key name %s for key slot %d", config->keys[i], i);
        }
    }

    el_game_gui_speed(config->scroll_speed);
    el_game_gui_display(config->fps, config->sharp, config->show_fps);
    el_game_judge_gauge_type(config->gauge);
    el_game_sound_volume(config->volume_master * config->volume_music / VOLUME_MAX);
    el_game_sfx_volume(config->volume_master * config->volume_sfx / VOLUME_MAX);
    el_game_skin_template();
    el_game_skin_load(config->skin);
    el_game_gui_skin_apply();
}

const char *el_game_config_fps_name(int fps)
{
    return fps >= 0 && fps < EL_GAME_FPS_COUNT ? fps_names[fps] : "";
}

int el_game_config_folder_add(struct el_game_config *config, const char *path)
{
    if (!path[0] || config->folder_count >= EL_GAME_CONFIG_FOLDERS)
    {
        return 1;
    }

    for (int i = 0; i < config->folder_count; i++)
    {
        if (!strcmp(config->folders[i], path))
        {
            return 1;
        }
    }

    snprintf(config->folders[config->folder_count], sizeof(config->folders[0]), "%s", path);
    config->folder_count++;

    return 0;
}

void el_game_config_folder_remove(struct el_game_config *config, int index)
{
    if (index < 0 || index >= config->folder_count)
    {
        return;
    }

    for (int i = index; i < config->folder_count - 1; i++)
    {
        snprintf(config->folders[i], sizeof(config->folders[i]), "%s", config->folders[i + 1]);
    }

    config->folder_count--;
}
