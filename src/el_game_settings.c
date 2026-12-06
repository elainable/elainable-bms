// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_settings.h"
#include "el_game_gui.h"
#include "el_game_keymap.h"
#include "el_lib_async.h"
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LIST_X 160
#define VALUE_X 560
#define TAB_Y 110
#define LIST_Y 170
#define ROW_H 38
#define OFFSET_STEP 1
#define OFFSET_MAX 500
#define SPEED_STEP 50
#define SPEED_MIN 100
#define SPEED_MAX 4000
#define CAPTURE_GUARD 0.15
#define MESSAGE_SEC 2.5
#define PATH_MAX_LEN 500
#define VALUE_W 560
#define FONT 22

enum {
    TAB_GAMEPLAY,
    TAB_DISPLAY,
    TAB_KEYS,
    TAB_MUSIC,
    TAB_COUNT,
};

enum {
    GAMEPLAY_OFFSET,
    GAMEPLAY_SPEED,
    GAMEPLAY_AUDIO,
    GAMEPLAY_COUNT,
};

enum {
    DISPLAY_FULLSCREEN,
    DISPLAY_FPS,
    DISPLAY_SCALING,
    DISPLAY_SHOW_FPS,
    DISPLAY_COUNT,
};

static const char *tab_names[TAB_COUNT] = { "GAMEPLAY", "DISPLAY", "KEYS", "MUSIC FOLDERS" };

static const int key_slots[EL_GAME_KEYMAP_SLOTS] = {
    0, EL_GAME_KEYMAP_SCRATCH_SUB, 1, 2, 3, 4, 5, 6, 7,
};

static const char *key_labels[EL_GAME_KEYMAP_SLOTS] = {
    "KEY SCRATCH", "KEY SCRATCH 2", "KEY 1", "KEY 2", "KEY 3", "KEY 4", "KEY 5", "KEY 6", "KEY 7",
};

static struct el_game_config *config;
static int tab;
static int selected;
static el_lib_async_atomic capturing;
static el_lib_async_atomic captured = -1;
static double capture_start;
static int typing;
static char typed[PATH_MAX_LEN];
static char message[160];
static double message_time;

static int pressed_or_repeat(int key)
{
    return IsKeyPressed(key) || IsKeyPressedRepeat(key);
}

static int clamp_int(int v, int min, int max)
{
    return v < min ? min : v > max ? max : v;
}

static int item_count(void)
{
    switch (tab)
    {
    case TAB_GAMEPLAY: return GAMEPLAY_COUNT;
    case TAB_DISPLAY: return DISPLAY_COUNT;
    case TAB_KEYS: return EL_GAME_KEYMAP_SLOTS;
    }

    return config->folder_count + 1;
}

static void message_show(const char *text)
{
    snprintf(message, sizeof(message), "%s", text);
    message_time = GetTime();
}

static void display_apply(void)
{
    el_game_gui_display(config->fps, config->sharp, config->show_fps);
}

static void gameplay_change(int dir)
{
    switch (selected)
    {
    case GAMEPLAY_OFFSET:
        config->offset_ms = clamp_int(config->offset_ms + dir * OFFSET_STEP, -OFFSET_MAX, OFFSET_MAX);
        break;
    case GAMEPLAY_SPEED:
        config->scroll_speed = clamp_int(config->scroll_speed + dir * SPEED_STEP, SPEED_MIN, SPEED_MAX);
        el_game_gui_speed(config->scroll_speed);
        break;
    case GAMEPLAY_AUDIO:
        config->exclusive = !config->exclusive;
        break;
    }
}

static void display_change(int dir)
{
    switch (selected)
    {
    case DISPLAY_FULLSCREEN:
        config->fullscreen = !config->fullscreen;

        if (config->fullscreen != el_game_gui_is_fullscreen())
        {
            el_game_gui_fullscreen();
        }
        break;
    case DISPLAY_FPS:
        config->fps = (config->fps + dir + EL_GAME_FPS_COUNT) % EL_GAME_FPS_COUNT;
        break;
    case DISPLAY_SCALING:
        config->sharp = !config->sharp;
        break;
    case DISPLAY_SHOW_FPS:
        config->show_fps = !config->show_fps;
        break;
    }

    display_apply();
}

static void item_change(int dir)
{
    if (tab == TAB_GAMEPLAY)
    {
        gameplay_change(dir);
    }
    else if (tab == TAB_DISPLAY)
    {
        display_change(dir);
    }
}

static void capture_finish(void)
{
    int code = el_lib_async_atomic_swap(&captured, -1);
    int slot = key_slots[selected];
    const char *name;

    if (code < 0 || GetTime() - capture_start < CAPTURE_GUARD)
    {
        return;
    }

    el_lib_async_atomic_set(&capturing, 0);
    name = el_game_keymap_code_name(code);

    if (name && !el_game_keymap_set_code(slot, code))
    {
        snprintf(config->keys[slot], sizeof(config->keys[slot]), "%s", name);
    }
}

static void folder_commit(void)
{
    char path[PATH_MAX_LEN + 64];
    const char *home = getenv("HOME");

    if (typed[0] == '~' && home)
    {
        snprintf(path, sizeof(path), "%s%s", home, typed + 1);
    }
    else
    {
        snprintf(path, sizeof(path), "%s", typed);
    }

    if (!DirectoryExists(path))
    {
        message_show(TextFormat("folder not found: %s", path));
        return;
    }

    if (el_game_config_folder_add(config, path))
    {
        message_show(config->folder_count >= EL_GAME_CONFIG_FOLDERS ? "too many folders" : "folder already added");
        return;
    }

    typing = 0;
}

static void typing_update(void)
{
    int c;
    size_t len = strlen(typed);

    while ((c = GetCharPressed()) > 0)
    {
        if (c >= 32 && c < 127 && len + 1 < sizeof(typed))
        {
            typed[len++] = (char)c;
            typed[len] = '\0';
        }
    }

    if (pressed_or_repeat(KEY_BACKSPACE) && len)
    {
        typed[len - 1] = '\0';
    }

    if (IsKeyPressed(KEY_ENTER))
    {
        folder_commit();
    }
}

static void menu_update(void)
{
    int count = item_count();

    if (IsKeyPressed(KEY_TAB))
    {
        int dir = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? TAB_COUNT - 1 : 1;

        tab = (tab + dir) % TAB_COUNT;
        selected = 0;
        return;
    }

    if (pressed_or_repeat(KEY_DOWN))
    {
        selected = (selected + 1) % count;
    }

    if (pressed_or_repeat(KEY_UP))
    {
        selected = (selected + count - 1) % count;
    }

    if (pressed_or_repeat(KEY_RIGHT))
    {
        item_change(1);
    }

    if (pressed_or_repeat(KEY_LEFT))
    {
        item_change(-1);
    }

    if (tab == TAB_MUSIC && selected < config->folder_count && IsKeyPressed(KEY_DELETE))
    {
        el_game_config_folder_remove(config, selected);
        selected = selected > 0 ? selected - 1 : 0;
    }

    if (!IsKeyPressed(KEY_ENTER))
    {
        return;
    }

    if (tab == TAB_KEYS)
    {
        capture_start = GetTime();
        el_lib_async_atomic_set(&captured, -1);
        el_lib_async_atomic_set(&capturing, 1);
    }
    else if (tab == TAB_MUSIC && selected == config->folder_count)
    {
        typed[0] = '\0';
        typing = 1;
        while (GetCharPressed() > 0)
        {
        }
    }
    else
    {
        item_change(1);
    }
}

static const char *path_fit(const char *path)
{
    static char out[PATH_MAX_LEN + 8];
    const char *home = getenv("HOME");
    size_t home_len = home ? strlen(home) : 0;
    const char *tail;

    if (home_len && !strncmp(path, home, home_len))
    {
        snprintf(out, sizeof(out), "~%s", path + home_len);
    }
    else
    {
        snprintf(out, sizeof(out), "%s", path);
    }

    if (MeasureText(out, FONT) <= VALUE_W)
    {
        return out;
    }

    tail = out;

    while (*tail && MeasureText(TextFormat("...%s", tail), FONT) > VALUE_W)
    {
        tail++;
    }

    return TextFormat("...%s", tail);
}

static const char *item_label(int item)
{
    static const char *gameplay[GAMEPLAY_COUNT] = { "JUDGE OFFSET", "SCROLL SPEED", "AUDIO" };
    static const char *display[DISPLAY_COUNT] = { "FULLSCREEN", "FPS", "SCALING", "SHOW FPS" };

    switch (tab)
    {
    case TAB_GAMEPLAY: return gameplay[item];
    case TAB_DISPLAY: return display[item];
    case TAB_KEYS: return key_labels[item];
    }

    return item < config->folder_count ? TextFormat("FOLDER %d", item + 1) : "+ ADD FOLDER";
}

static const char *item_value(int item)
{
    if (tab == TAB_KEYS && item == selected && el_lib_async_atomic_get(&capturing))
    {
        return "press a key...";
    }

    if (tab == TAB_GAMEPLAY)
    {
        switch (item)
        {
        case GAMEPLAY_OFFSET: return TextFormat("%+d ms", config->offset_ms);
        case GAMEPLAY_SPEED: return TextFormat("%d", config->scroll_speed);
        }

        return config->exclusive ? "EXCLUSIVE (restart)" : "SHARED (restart)";
    }

    if (tab == TAB_DISPLAY)
    {
        switch (item)
        {
        case DISPLAY_FULLSCREEN: return config->fullscreen ? "ON" : "OFF";
        case DISPLAY_FPS: return el_game_config_fps_name(config->fps);
        case DISPLAY_SCALING: return config->sharp ? "SHARP" : "SMOOTH";
        }

        return config->show_fps ? "ON" : "OFF";
    }

    if (tab == TAB_KEYS)
    {
        return config->keys[key_slots[item]];
    }

    if (item == config->folder_count)
    {
        return typing ? TextFormat("%s_", typed) : "";
    }

    return path_fit(config->folders[item]);
}

static void tabs_draw(void)
{
    int x = LIST_X;

    for (int i = 0; i < TAB_COUNT; i++)
    {
        int w = MeasureText(tab_names[i], 22) + 32;

        if (i == tab)
        {
            DrawRectangle(x - 16, TAB_Y - 8, w, 38, (Color){ 40, 60, 90, 255 });
        }

        DrawText(tab_names[i], x, TAB_Y, 22, i == tab ? RAYWHITE : GRAY);
        x += w + 16;
    }
}

static const char *help_text(void)
{
    if (el_lib_async_atomic_get(&capturing))
    {
        return "press the new key   (a key the game can't use cancels)";
    }

    if (typing)
    {
        return "type the folder path (~ = home)   ENTER add   ESC cancel";
    }

    if (tab == TAB_MUSIC)
    {
        return "UP/DOWN select   ENTER add folder   DELETE remove   TAB next   ESC save and back";
    }

    return "UP/DOWN select   LEFT/RIGHT change   ENTER set   TAB next   ESC save and back";
}

static void settings_draw(void)
{
    int count = item_count();

    DrawText("SETTINGS", LIST_X, 40, 40, RAYWHITE);
    tabs_draw();

    for (int i = 0; i < count; i++)
    {
        int y = LIST_Y + i * ROW_H;
        Color c = i == selected ? RAYWHITE : LIGHTGRAY;

        if (i == selected)
        {
            DrawRectangle(LIST_X - 20, y - 6, 1000, ROW_H - 4, (Color){ 40, 60, 90, 255 });
        }

        DrawText(item_label(i), LIST_X, y, FONT, c);
        DrawText(item_value(i), VALUE_X, y, FONT, i == selected ? SKYBLUE : c);
    }

    if (message[0] && GetTime() - message_time < MESSAGE_SEC)
    {
        DrawText(message, LIST_X, 640, 20, RED);
    }

    DrawText(help_text(), LIST_X, 680, 18, GRAY);
}

void el_game_settings_open(struct el_game_config *c)
{
    config = c;
    tab = TAB_GAMEPLAY;
    selected = 0;
    typing = 0;
    message[0] = '\0';
    el_lib_async_atomic_set(&capturing, 0);
    el_lib_async_atomic_set(&captured, -1);
}

int el_game_settings_capture(int code, int pressed)
{
    if (!el_lib_async_atomic_get(&capturing))
    {
        return 0;
    }

    if (pressed)
    {
        el_lib_async_atomic_set(&captured, code);
    }

    return 1;
}

int el_game_settings_frame(void)
{
    int busy = el_lib_async_atomic_get(&capturing) || typing;

    if (el_lib_async_atomic_get(&capturing))
    {
        capture_finish();
    }
    else if (typing)
    {
        typing_update();
    }
    else
    {
        menu_update();
    }

    int state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    settings_draw();
    el_game_gui_end();

    if (state == EL_GAME_GUI_BACK && typing)
    {
        typing = 0;
        return EL_GAME_GUI_CONTINUE;
    }

    if (state == EL_GAME_GUI_BACK && !busy)
    {
        el_game_config_save(config);
        el_game_config_apply(config);
        return EL_GAME_GUI_BACK;
    }

    return EL_GAME_GUI_CONTINUE;
}
