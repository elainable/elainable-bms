// made by Claude

#include "el_game_keymap.h"
#include "el_lib_arr.h"
#include <linux/input-event-codes.h>

static const int lane_keys[] = {
    KEY_LEFTSHIFT, KEY_S, KEY_D, KEY_F, KEY_SPACE, KEY_J, KEY_K, KEY_L,
};

int el_game_keymap_lane(int code)
{
    for (int i = 0; i < (int)el_lib_arr_len(lane_keys); i++)
    {
        if (lane_keys[i] == code)
        {
            return i;
        }
    }

    return -1;
}
