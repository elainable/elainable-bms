// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_input.h"
#include "el_game_keymap.h"
#include "el_system_input.h"
#include "el_lib_arr.h"
#include <raylib.h>
#include <string.h>
#include <sys/time.h>

struct window_key {
    int         key;
    const char  *name;
};

static const struct window_key keys[] = {
    { KEY_A, "A" }, { KEY_B, "B" }, { KEY_C, "C" }, { KEY_D, "D" }, { KEY_E, "E" },
    { KEY_F, "F" }, { KEY_G, "G" }, { KEY_H, "H" }, { KEY_I, "I" }, { KEY_J, "J" },
    { KEY_K, "K" }, { KEY_L, "L" }, { KEY_M, "M" }, { KEY_N, "N" }, { KEY_O, "O" },
    { KEY_P, "P" }, { KEY_Q, "Q" }, { KEY_R, "R" }, { KEY_S, "S" }, { KEY_T, "T" },
    { KEY_U, "U" }, { KEY_V, "V" }, { KEY_W, "W" }, { KEY_X, "X" }, { KEY_Y, "Y" },
    { KEY_Z, "Z" },
    { KEY_ONE, "1" }, { KEY_TWO, "2" }, { KEY_THREE, "3" }, { KEY_FOUR, "4" }, { KEY_FIVE, "5" },
    { KEY_SIX, "6" }, { KEY_SEVEN, "7" }, { KEY_EIGHT, "8" }, { KEY_NINE, "9" }, { KEY_ZERO, "0" },
    { KEY_SPACE, "SPACE" }, { KEY_ENTER, "ENTER" }, { KEY_TAB, "TAB" },
    { KEY_LEFT_SHIFT, "LEFTSHIFT" }, { KEY_RIGHT_SHIFT, "RIGHTSHIFT" },
    { KEY_LEFT_CONTROL, "LEFTCTRL" }, { KEY_RIGHT_CONTROL, "RIGHTCTRL" },
    { KEY_LEFT_ALT, "LEFTALT" }, { KEY_RIGHT_ALT, "RIGHTALT" },
    { KEY_COMMA, "COMMA" }, { KEY_PERIOD, "DOT" }, { KEY_SLASH, "SLASH" },
    { KEY_SEMICOLON, "SEMICOLON" }, { KEY_APOSTROPHE, "APOSTROPHE" },
    { KEY_LEFT_BRACKET, "LEFTBRACE" }, { KEY_RIGHT_BRACKET, "RIGHTBRACE" },
    { KEY_UP, "UP" }, { KEY_DOWN, "DOWN" }, { KEY_LEFT, "LEFT" }, { KEY_RIGHT, "RIGHT" },
};

static const char *mode_names[] = { "evdev", "window" };

static int mode = EL_GAME_INPUT_EVDEV;
static int codes[el_lib_arr_len(keys)];
static int held[el_lib_arr_len(keys)];
static int queued[el_lib_arr_len(keys)];
static int codes_ready;

static long long now_us(void)
{
    struct timeval tv;

    gettimeofday(&tv, NULL);

    return tv.tv_sec * 1000000LL + tv.tv_usec;
}

static void codes_load(void)
{
    for (size_t i = 0; i < el_lib_arr_len(keys); i++)
    {
        codes[i] = el_game_keymap_code(keys[i].name);
    }

    codes_ready = 1;
}

static void emit(size_t index, int pressed, long long time_us)
{
    struct el_sys_input_data data = {
        .time_us = time_us,
        .code = codes[index],
        .pressed = pressed,
    };

    held[index] = pressed;
    el_sys_input_event_emit(&data, NULL);
}

void el_game_input_mode_set(int value)
{
    mode = value == EL_GAME_INPUT_WINDOW ? EL_GAME_INPUT_WINDOW : EL_GAME_INPUT_EVDEV;
    memset(held, 0, sizeof(held));
}

int el_game_input_mode(void)
{
    return mode;
}

const char *el_game_input_mode_name(int value)
{
    return mode_names[value == EL_GAME_INPUT_WINDOW];
}

int el_game_input_mode_parse(const char *name)
{
    return name && !strcmp(name, mode_names[EL_GAME_INPUT_WINDOW]) ? EL_GAME_INPUT_WINDOW : EL_GAME_INPUT_EVDEV;
}

void el_game_input_window_poll(void)
{
    if (mode != EL_GAME_INPUT_WINDOW)
    {
        return;
    }

    if (!codes_ready)
    {
        codes_load();
    }

    long long time_us = now_us();
    int key;

    memset(queued, 0, sizeof(queued));

    while ((key = GetKeyPressed()))
    {
        for (size_t i = 0; i < el_lib_arr_len(keys); i++)
        {
            if (keys[i].key == key)
            {
                queued[i] = 1;
            }
        }
    }

    for (size_t i = 0; i < el_lib_arr_len(keys); i++)
    {
        if (codes[i] < 0)
        {
            continue;
        }

        if (queued[i] && held[i])
        {
            emit(i, 0, time_us);
        }

        if (queued[i] || (!held[i] && IsKeyDown(keys[i].key)))
        {
            emit(i, 1, time_us);
        }

        if (held[i] && !IsKeyDown(keys[i].key))
        {
            emit(i, 0, time_us);
        }
    }
}
