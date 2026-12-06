// made by Claude

#ifndef EL_GAME_SKIN_H
#define EL_GAME_SKIN_H

#include <stddef.h>

#define EL_GAME_SKIN_LANES 8
#define EL_GAME_SKIN_JUDGES 5
#define EL_GAME_SKIN_DECK_BARS 0
#define EL_GAME_SKIN_DECK_TURNTABLE 1
#define EL_GAME_SKIN_HUD_SIMPLE 0
#define EL_GAME_SKIN_HUD_CABINET 1
#define EL_GAME_SKIN_SELECT_PANELS 0
#define EL_GAME_SKIN_SELECT_WHEEL 1
#define EL_GAME_SKIN_SELECT_CABINET 2
#define EL_GAME_SKIN_WIDTH 1280
#define EL_GAME_SKIN_MARGIN 80
#define EL_GAME_SKIN_BUILTIN "elainable"

#define EL_GAME_SKIN_BAD_NAME 1
#define EL_GAME_SKIN_EXISTS 2
#define EL_GAME_SKIN_WRITE_FAILED 3
#define EL_GAME_SKIN_NOT_FOUND 4

#define EL_GAME_SKIN_ALIGN_CUSTOM 0
#define EL_GAME_SKIN_ALIGN_LEFT 1
#define EL_GAME_SKIN_ALIGN_CENTER 2
#define EL_GAME_SKIN_ALIGN_RIGHT 3

struct el_game_skin_color {
    unsigned char   r;
    unsigned char   g;
    unsigned char   b;
    unsigned char   a;
};

enum {
    EL_GAME_SKIN_FILE_BACKGROUND,
    EL_GAME_SKIN_FILE_NOTE,
    EL_GAME_SKIN_FILE_SCRATCH,
    EL_GAME_SKIN_FILE_LN,
    EL_GAME_SKIN_FILE_LANE,
    EL_GAME_SKIN_FILE_JUDGE_LINE,
    EL_GAME_SKIN_FILE_BEAM,
    EL_GAME_SKIN_FILE_BOMB,
    EL_GAME_SKIN_FILE_SELECT_BACKGROUND,
    EL_GAME_SKIN_FILE_BAR,
    EL_GAME_SKIN_FILE_BAR_ACTIVE,
    EL_GAME_SKIN_FILE_PANEL,
    EL_GAME_SKIN_FILE_OVERLAY,
    EL_GAME_SKIN_FILE_SOUND_MOVE,
    EL_GAME_SKIN_FILE_SOUND_GAUGE,
    EL_GAME_SKIN_FILE_SOUND_START,
    EL_GAME_SKIN_FILE_SOUND_SETTINGS,
    EL_GAME_SKIN_FILE_FONT,
    EL_GAME_SKIN_FILE_DECK,
    EL_GAME_SKIN_FILE_TURNTABLE,
    EL_GAME_SKIN_FILE_KEY_WHITE,
    EL_GAME_SKIN_FILE_KEY_BLUE,
    EL_GAME_SKIN_FILE_KEY_WHITE_DOWN,
    EL_GAME_SKIN_FILE_KEY_BLUE_DOWN,
    EL_GAME_SKIN_FILE_HUD,
    EL_GAME_SKIN_FILE_GAUGE,
    EL_GAME_SKIN_FILE_DIGITS,
    EL_GAME_SKIN_FILE_JUDGE,
    EL_GAME_SKIN_FILE_COVER,
    EL_GAME_SKIN_FILE_NOTE_BLUE,
    EL_GAME_SKIN_FILE_LN_BLUE,
    EL_GAME_SKIN_FILE_LN_SCRATCH,
    EL_GAME_SKIN_FILES,
};

struct el_game_skin {
    char                        name[64];
    char                        dir[600];
    int                         lanes_x;
    int                         lanes_align;
    int                         scratch_right;
    int                         scratch_width;
    int                         key_width;
    int                         blue_width;
    int                         lane_gap;
    int                         judge_y;
    int                         note_height;
    int                         beam_height;
    int                         beam_alpha;
    int                         judge_text_y;
    int                         judge_size;
    int                         gauge_y;
    int                         background_dim;
    int                         bomb_size;
    int                         bomb_time;
    int                         deck_style;
    int                         deck_height;
    int                         lane_cover;
    int                         hud_style;
    int                         bga_show;
    int                         bga_dim;
    int                         select_style;
    int                         bar_height;
    int                         sound_volume;
    int                         show_fast_slow;
    int                         note_tint;
    struct el_game_skin_color   background;
    struct el_game_skin_color   lane;
    struct el_game_skin_color   lane_line;
    struct el_game_skin_color   judge_line;
    struct el_game_skin_color   accent;
    struct el_game_skin_color   panel;
    struct el_game_skin_color   notes[EL_GAME_SKIN_LANES];
    struct el_game_skin_color   judges[EL_GAME_SKIN_JUDGES];
    struct el_game_skin_color   fast;
    struct el_game_skin_color   slow;
    char                        files[EL_GAME_SKIN_FILES][1100];
};

const struct el_game_skin   *el_game_skin_get(void);
int                         el_game_skin_load(const char *name);
int                         el_game_skin_list(char (**names)[64]);
void                        el_game_skin_template(void);
struct el_game_skin         *el_game_skin_edit(void);
int                         el_game_skin_save(void);
int                         el_game_skin_save_as(const char *name);
int                         el_game_skin_import(const char *src, char *name_out, size_t size);
void                        el_game_skin_align(struct el_game_skin *skin);
const char                  *el_game_skin_align_name(int align);
int                         el_game_skin_lanes_width(const struct el_game_skin *skin);
int                         el_game_skin_lane_width(const struct el_game_skin *skin, int lane);
int                         el_game_skin_lane_offset(const struct el_game_skin *skin, int lane);
int                         el_game_skin_take_file(int file, const char *src);
int                         el_game_skin_file_ok(int file, const char *path);
int                         el_game_skin_file_is_sound(int file);
int                         el_game_skin_image_size(const char *path, unsigned *w, unsigned *h);

#define EL_GAME_SKIN_IMAGE_MAX_SIDE 8192

#endif
