// made by Claude

#include "el_game_keymap.h"
#include "el_lib_arr.h"
#include <linux/input-event-codes.h>
#include <strings.h>

struct key_name {
    const char  *name;
    int         code;
};

static const struct key_name names[] = {
    { "A", KEY_A }, { "B", KEY_B }, { "C", KEY_C }, { "D", KEY_D }, { "E", KEY_E },
    { "F", KEY_F }, { "G", KEY_G }, { "H", KEY_H }, { "I", KEY_I }, { "J", KEY_J },
    { "K", KEY_K }, { "L", KEY_L }, { "M", KEY_M }, { "N", KEY_N }, { "O", KEY_O },
    { "P", KEY_P }, { "Q", KEY_Q }, { "R", KEY_R }, { "S", KEY_S }, { "T", KEY_T },
    { "U", KEY_U }, { "V", KEY_V }, { "W", KEY_W }, { "X", KEY_X }, { "Y", KEY_Y },
    { "Z", KEY_Z },
    { "1", KEY_1 }, { "2", KEY_2 }, { "3", KEY_3 }, { "4", KEY_4 }, { "5", KEY_5 },
    { "6", KEY_6 }, { "7", KEY_7 }, { "8", KEY_8 }, { "9", KEY_9 }, { "0", KEY_0 },
    { "SPACE", KEY_SPACE }, { "ENTER", KEY_ENTER }, { "TAB", KEY_TAB },
    { "LEFTSHIFT", KEY_LEFTSHIFT }, { "RIGHTSHIFT", KEY_RIGHTSHIFT },
    { "LEFTCTRL", KEY_LEFTCTRL }, { "RIGHTCTRL", KEY_RIGHTCTRL },
    { "LEFTALT", KEY_LEFTALT }, { "RIGHTALT", KEY_RIGHTALT },
    { "COMMA", KEY_COMMA }, { "DOT", KEY_DOT }, { "SLASH", KEY_SLASH },
    { "SEMICOLON", KEY_SEMICOLON }, { "APOSTROPHE", KEY_APOSTROPHE },
    { "LEFTBRACE", KEY_LEFTBRACE }, { "RIGHTBRACE", KEY_RIGHTBRACE },
    { "UP", KEY_UP }, { "DOWN", KEY_DOWN }, { "LEFT", KEY_LEFT }, { "RIGHT", KEY_RIGHT },
};

static int slot_keys[EL_GAME_KEYMAP_SLOTS] = {
    KEY_LEFTSHIFT, KEY_S, KEY_D, KEY_F, KEY_SPACE, KEY_J, KEY_K, KEY_L, KEY_LEFTCTRL,
};

static int slot_held[EL_GAME_KEYMAP_SLOTS];

static int slot_lane(int slot)
{
    return slot == EL_GAME_KEYMAP_SCRATCH_SUB ? 0 : slot;
}

static int slot_find(int code)
{
    for (int i = 0; i < EL_GAME_KEYMAP_SLOTS; i++)
    {
        if (slot_keys[i] == code)
        {
            return i;
        }
    }

    return -1;
}

int el_game_keymap_lane(int code)
{
    int slot = slot_find(code);

    return slot < 0 ? -1 : slot_lane(slot);
}

int el_game_keymap_hold(int code, int pressed)
{
    int slot = slot_find(code);

    if (slot < 0)
    {
        return -1;
    }

    slot_held[slot] = pressed;

    if (pressed)
    {
        return 1;
    }

    for (int i = 0; i < EL_GAME_KEYMAP_SLOTS; i++)
    {
        if (slot_held[i] && slot_lane(i) == slot_lane(slot))
        {
            return -1;
        }
    }

    return 0;
}

int el_game_keymap_set(int slot, const char *name)
{
    if (slot < 0 || slot >= EL_GAME_KEYMAP_SLOTS)
    {
        return 1;
    }

    for (size_t i = 0; i < el_lib_arr_len(names); i++)
    {
        if (!strcasecmp(names[i].name, name))
        {
            slot_keys[slot] = names[i].code;
            return 0;
        }
    }

    return 1;
}

int el_game_keymap_set_code(int slot, int code)
{
    if (slot < 0 || slot >= EL_GAME_KEYMAP_SLOTS || !el_game_keymap_code_name(code))
    {
        return 1;
    }

    slot_keys[slot] = code;

    return 0;
}

int el_game_keymap_code(const char *name)
{
    for (size_t i = 0; i < el_lib_arr_len(names); i++)
    {
        if (!strcasecmp(names[i].name, name))
        {
            return names[i].code;
        }
    }

    return -1;
}

const char *el_game_keymap_code_name(int code)
{
    for (size_t i = 0; i < el_lib_arr_len(names); i++)
    {
        if (names[i].code == code)
        {
            return names[i].name;
        }
    }

    return NULL;
}

const char *el_game_keymap_name(int slot)
{
    if (slot < 0 || slot >= EL_GAME_KEYMAP_SLOTS)
    {
        return "";
    }

    for (size_t i = 0; i < el_lib_arr_len(names); i++)
    {
        if (names[i].code == slot_keys[slot])
        {
            return names[i].name;
        }
    }

    return "";
}
