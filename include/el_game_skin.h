// made by Claude

#ifndef EL_GAME_SKIN_H
#define EL_GAME_SKIN_H

#include <stddef.h>

#define EL_GAME_SKIN_LANES 8
#define EL_GAME_SKIN_JUDGES 5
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
    EL_GAME_SKIN_FILE_FONT,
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
    int                         lane_gap;
    int                         judge_y;
    int                         note_height;
    int                         beam_height;
    int                         beam_alpha;
    int                         judge_text_y;
    int                         judge_size;
    int                         gauge_y;
    int                         background_dim;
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
int                         el_game_skin_take_file(int file, const char *src);
int                         el_game_skin_file_ok(int file, const char *path);
int                         el_game_skin_image_size(const char *path, unsigned *w, unsigned *h);

#define EL_GAME_SKIN_IMAGE_MAX_SIDE 8192

#endif
