// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_settings.h"
#include "el_game_gui.h"
#include "el_game_keymap.h"
#include "el_game_input.h"
#include "el_game_skin.h"
#include "el_lib_async.h"
#include <ctype.h>
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#define LIST_X 160
#define VALUE_X 560
#define SKIN_VALUE_X 420
#define TAB_Y 110
#define LIST_Y 170
#define ROW_H 38
#define VISIBLE_ROWS 11
#define DESC_Y 600
#define MESSAGE_Y 632
#define HELP_Y 684
#define OFFSET_MAX 500
#define SPEED_MIN 100
#define SPEED_MAX 4000
#define VOLUME_MAX 100
#define CAPTURE_GUARD 0.15
#define MESSAGE_SEC 3.0
#define NAME_MAX_LEN 64
#define FONT 22
#define SMALL 16
#define SCREEN_W 1280
#define SCREEN_H 720
#define SKIN_COLORS (8 + EL_GAME_SKIN_LANES + EL_GAME_SKIN_JUDGES)
#define PREVIEW_X 940
#define PREVIEW_W 300
#define MAP_Y 170
#define ZOOM_Y 360
#define ZOOM_H 240
#define BAR_W 1000
#define SKIN_BAR_W 780
#define SLIDER_W 220
#define CHOICE_W 240
#define FOLDER_TEXT_W 440
#define BROWSE_MAX 4096

enum {
    TAB_GAMEPLAY,
    TAB_DISPLAY,
    TAB_KEYS,
    TAB_MUSIC,
    TAB_SKIN,
    TAB_COUNT,
};

enum {
    GAMEPLAY_OFFSET,
    GAMEPLAY_SPEED,
    GAMEPLAY_AUDIO,
    GAMEPLAY_INPUT,
    GAMEPLAY_VOLUME_MASTER,
    GAMEPLAY_VOLUME_MUSIC,
    GAMEPLAY_VOLUME_SFX,
    GAMEPLAY_COUNT,
};

enum {
    DISPLAY_FULLSCREEN,
    DISPLAY_FPS,
    DISPLAY_SCALING,
    DISPLAY_SHOW_FPS,
    DISPLAY_SKIN,
    DISPLAY_COUNT,
};

enum {
    SKIN_H_SKIN,
    SKIN_CURRENT,
    SKIN_IMPORT,
    SKIN_H_LAYOUT,
    SKIN_ALIGN,
    SKIN_LANES_X,
    SKIN_SCRATCH_SIDE,
    SKIN_SCRATCH_WIDTH,
    SKIN_KEY_WIDTH,
    SKIN_BLUE_WIDTH,
    SKIN_LANE_GAP,
    SKIN_JUDGE_Y,
    SKIN_NOTE_HEIGHT,
    SKIN_H_PLAY,
    SKIN_BEAM_HEIGHT,
    SKIN_BEAM_ALPHA,
    SKIN_JUDGE_TEXT_Y,
    SKIN_JUDGE_SIZE,
    SKIN_FAST_SLOW,
    SKIN_GAUGE_Y,
    SKIN_BG_DIM,
    SKIN_BOMB_SIZE,
    SKIN_BOMB_TIME,
    SKIN_DECK,
    SKIN_DECK_HEIGHT,
    SKIN_LANE_COVER,
    SKIN_HUD,
    SKIN_BGA,
    SKIN_BGA_DIM,
    SKIN_H_SELECT,
    SKIN_SELECT_STYLE,
    SKIN_BAR_HEIGHT,
    SKIN_SOUND_VOLUME,
    SKIN_H_COLORS,
    SKIN_COLOR,
    SKIN_H_FILES = SKIN_COLOR + SKIN_COLORS,
    SKIN_FILE,
    SKIN_NOTE_TINT = SKIN_FILE + EL_GAME_SKIN_FILES,
    SKIN_H_SAVE,
    SKIN_SAVE,
    SKIN_SAVE_AS,
    SKIN_RELOAD,
    SKIN_COUNT,
};

enum {
    BROWSE_MUSIC,
    BROWSE_SKIN,
    BROWSE_FILE,
};

enum {
    BUTTON_NORMAL,
    BUTTON_DANGER,
    BUTTON_PRIMARY,
};

enum {
    KIND_RANGE,
    KIND_CHOICE,
    KIND_SWITCH,
    KIND_KEY,
    KIND_FOLDER,
    KIND_ADD,
    KIND_COLOR,
    KIND_ACTION,
    KIND_HEADER,
    KIND_FILE,
};

struct range {
    int         *value;
    int         min;
    int         max;
    int         step;
    int         big;
    const char  *format;
};

static const char *tab_names[TAB_COUNT] = { "Gameplay", "Display", "Keys", "Music folders", "Skin" };

static const int key_slots[EL_GAME_KEYMAP_SLOTS] = {
    0, EL_GAME_KEYMAP_SCRATCH_SUB, 1, 2, 3, 4, 5, 6, 7,
};

static const char *key_labels[EL_GAME_KEYMAP_SLOTS] = {
    "Scratch", "Scratch (2nd key)", "Key 1", "Key 2", "Key 3", "Key 4", "Key 5", "Key 6", "Key 7",
};

static const char *color_labels[SKIN_COLORS] = {
    "Background", "Lane", "Lane line", "Judge line", "Menu accent", "Menu panel",
    "Scratch notes", "Key 1 notes", "Key 2 notes", "Key 3 notes",
    "Key 4 notes", "Key 5 notes", "Key 6 notes", "Key 7 notes",
    "PGreat text", "Great text", "Good text", "Bad text", "Poor text", "Fast text", "Slow text",
};

static const char *file_labels[EL_GAME_SKIN_FILES] = {
    "Background image", "Note image", "Scratch note image", "Long note image",
    "Lane image", "Judge line image", "Key beam image", "Hit effect image",
    "Select background", "Song bar image", "Selected bar image", "Info panel image", "Overlay image",
    "Move sound", "Gauge sound", "Start sound", "Settings sound", "Font",
    "Deck image", "Turntable image", "White key image", "Blue key image", "White key pressed", "Blue key pressed",
    "HUD panel image", "Gauge segment image", "Digits image (0-9)", "Judge image (5 rows)", "Lane cover image",
    "Blue note image", "Blue long note image", "Scratch long note image",
};

static const char *channel_names[4] = { "R", "G", "B", "A" };

static const Color col_track = { 28, 28, 40, 255 };
static const Color col_folder = { 230, 190, 90, 255 };

static struct el_game_config *config;
static int tab;
static int selected;
static int scroll;
static int follow;
static el_lib_async_atomic capturing;
static el_lib_async_atomic captured = -1;
static double capture_start;
static int typing;
static char typed[NAME_MAX_LEN];
static char message[200];
static double message_time;
static int message_ok;
static int channel;
static int skin_dirty;

static float sel_anim;
static float scroll_anim;
static float tab_x_anim;
static float tab_w_anim;
static float hover_anim[64];
static float switch_anim[2];
static int anim_key = -1;
static int anim_snap;
static double open_time;
static int clip_on;
static Rectangle clip_rect;

static int input_pass;
static int locked;
static int consumed;
static int mouse_hot;
static int cursor_hand;
static int drag_id = -1;
static int back_clicked;
static Vector2 mouse;

static int browsing;
static int browse_mode;
static char browse_is_skin[BROWSE_MAX];
static char browse_is_file[BROWSE_MAX];
static int browse_target;
static char browse_path[1024];
static char browse_names[BROWSE_MAX][256];
static int browse_count;

static int clamp_int(int v, int min, int max)
{
    return v < min ? min : v > max ? max : v;
}

static int pressed_or_repeat(int key)
{
    return IsKeyPressed(key) || IsKeyPressedRepeat(key);
}

static int shift_down(void)
{
    return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
}

static Color color_of(struct el_game_skin_color c)
{
    return (Color){ c.r, c.g, c.b, c.a };
}

static Color accent(void)
{
    return color_of(el_game_skin_get()->accent);
}

static Color accent_mix(float k, unsigned char alpha)
{
    Color a = accent();

    return (Color){ (unsigned char)(12 + a.r * k), (unsigned char)(12 + a.g * k), (unsigned char)(18 + a.b * k), alpha };
}

static Color col_select(void)
{
    return accent_mix(0.32f, 240);
}

static Color col_hover(void)
{
    return accent_mix(0.16f, 200);
}

static void message_show(const char *text)
{
    snprintf(message, sizeof(message), "%s", text);
    message_time = GetTime();
    message_ok = 0;
}

static void message_good(const char *text)
{
    message_show(text);
    message_ok = 1;
}

static void d_rect(Rectangle r, Color c)
{
    if (!input_pass)
    {
        DrawRectangleRec(r, c);
    }
}

static void d_round(Rectangle r, float roundness, Color c)
{
    if (!input_pass)
    {
        DrawRectangleRounded(r, roundness, 8, c);
    }
}

static void d_text(const char *text, int x, int y, int size, Color c)
{
    if (!input_pass)
    {
        el_game_gui_text(text, x, y, size, c);
    }
}

static void d_text_center(const char *text, Rectangle r, int size, Color c)
{
    d_text(text, (int)(r.x + (r.width - el_game_gui_text_width(text, size)) / 2), (int)(r.y + (r.height - size) / 2), size, c);
}

static int hovering(Rectangle r)
{
    if (clip_on && !CheckCollisionPointRec(mouse, clip_rect))
    {
        return 0;
    }

    return !locked && CheckCollisionPointRec(mouse, r);
}

static float approach(float v, float target, float speed)
{
    float k = GetFrameTime() * speed;

    return v + (target - v) * (k > 1 ? 1 : k);
}

static Color color_mix(Color a, Color b, float t)
{
    return (Color){
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        (unsigned char)(a.a + (b.a - a.a) * t),
    };
}

static const char *capital(const char *text)
{
    static char out[64];

    snprintf(out, sizeof(out), "%s", text);
    out[0] = (char)toupper((unsigned char)out[0]);

    return out;
}

static int click(Rectangle r)
{
    if (!hovering(r))
    {
        return 0;
    }

    mouse_hot = 1;

    if (!input_pass || consumed || !IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        return 0;
    }

    consumed = 1;

    return 1;
}

static float roundness(Rectangle r, float radius)
{
    float side = r.width < r.height ? r.width : r.height;

    return side > 0 ? radius * 2 / side : 0;
}

static float hot_anim(Rectangle r, int hot)
{
    static struct {
        int     key;
        float   t;
    } cache[64];
    int key = (int)r.x * 7919 + (int)r.y * 31 + (int)r.width + 1;
    int i = (int)((unsigned)key % 64);

    if (cache[i].key != key)
    {
        cache[i].key = key;
        cache[i].t = 0;
    }

    if (!input_pass)
    {
        cache[i].t = approach(cache[i].t, hot ? 1.0f : 0.0f, 16);
    }

    return cache[i].t;
}

static int pressing(Rectangle r)
{
    return hovering(r) && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
}

static void surface(Rectangle r, float radius, Color fill, Color edge)
{
    if (input_pass)
    {
        return;
    }

    DrawRectangleRounded(r, roundness(r, radius), 10, fill);
    DrawRectangleRoundedLinesEx(r, roundness(r, radius), 10, 1.0f, edge);
}

static int button(Rectangle r, const char *label, int style)
{
    float h = hot_anim(r, hovering(r));
    Rectangle face = r;
    Color fill;
    Color edge;
    Color text;

    if (pressing(r))
    {
        face.y += 1;
        h *= 0.6f;
    }

    if (style == BUTTON_PRIMARY)
    {
        fill = color_mix(accent_mix(0.55f, 255), accent_mix(0.78f, 255), h);
        edge = Fade(WHITE, 0.10f + 0.15f * h);
        text = RAYWHITE;
    }
    else if (style == BUTTON_DANGER)
    {
        fill = color_mix((Color){ 255, 255, 255, 10 }, (Color){ 200, 60, 75, 200 }, h);
        edge = color_mix((Color){ 255, 110, 125, 90 }, (Color){ 255, 140, 150, 160 }, h);
        text = color_mix((Color){ 255, 135, 145, 255 }, RAYWHITE, h);
    }
    else
    {
        fill = Fade(WHITE, 0.05f + 0.09f * h);
        edge = Fade(WHITE, 0.14f + 0.18f * h);
        text = color_mix(LIGHTGRAY, RAYWHITE, h);
    }

    surface(face, 8, fill, edge);
    d_text_center(label, face, SMALL + 2, text);

    return click(r);
}

static void chevron(int cx, int cy, int dir, Color c)
{
    if (input_pass)
    {
        return;
    }

    DrawLineEx((Vector2){ (float)cx - 3 * dir, (float)cy - 6 }, (Vector2){ (float)cx + 3 * dir, (float)cy }, 2.0f, c);
    DrawLineEx((Vector2){ (float)cx + 3 * dir, (float)cy }, (Vector2){ (float)cx - 3 * dir, (float)cy + 6 }, 2.0f, c);
}

static int round_button(Rectangle r, int plus)
{
    float h = hot_anim(r, hovering(r));
    float cx = r.x + r.width / 2;
    float cy = r.y + r.height / 2 + (pressing(r) ? 1 : 0);
    Color c = color_mix(LIGHTGRAY, RAYWHITE, h);

    if (!input_pass)
    {
        DrawCircle((int)cx, (int)cy, r.width / 2, Fade(WHITE, 0.05f + 0.10f * h));
        DrawCircleLines((int)cx, (int)cy, r.width / 2, Fade(WHITE, 0.16f + 0.18f * h));
        DrawLineEx((Vector2){ cx - 6, cy }, (Vector2){ cx + 6, cy }, 2.0f, c);

        if (plus)
        {
            DrawLineEx((Vector2){ cx, cy - 6 }, (Vector2){ cx, cy + 6 }, 2.0f, c);
        }
    }

    return click(r);
}

static int slider(int id, Rectangle r, int value, int min, int max, Color from, Color to, int filled)
{
    Rectangle hit = { r.x - 8, r.y - 12, r.width + 16, r.height + 24 };
    float t = max > min ? (float)(value - min) / (float)(max - min) : 0;
    int hot = hovering(hit) || drag_id == id;

    if (click(hit))
    {
        drag_id = id;
    }

    if (input_pass && drag_id == id && IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        float k = (mouse.x - r.x) / r.width;

        k = k < 0 ? 0 : k > 1 ? 1 : k;
        value = min + (int)(k * (float)(max - min) + 0.5f);
        t = k;
    }

    if (input_pass)
    {
        return value;
    }

    if (filled)
    {
        DrawRectangleRounded(r, 1.0f, 8, col_track);
        DrawRectangleRounded((Rectangle){ r.x, r.y, r.width * t, r.height }, 1.0f, 8, from);
    }
    else
    {
        DrawRectangleRec(r, col_track);
        DrawRectangleGradientH((int)r.x, (int)r.y, (int)r.width, (int)r.height, from, to);
    }

    DrawCircle((int)(r.x + r.width * t), (int)(r.y + r.height / 2), hot ? 9.0f : 7.0f, RAYWHITE);

    return value;
}

static const char *text_fit_width(const char *text, int width)
{
    static char out[256];
    size_t len;

    if (el_game_gui_text_width(text, FONT - 2) <= width)
    {
        return text;
    }

    snprintf(out, sizeof(out), "%s", text);
    len = strlen(out);

    while (len > 0 && el_game_gui_text_width(TextFormat("%s...", out), FONT - 2) > width)
    {
        out[--len] = '\0';
    }

    return TextFormat("%s...", out);
}

static const char *path_fit(const char *path, int width)
{
    static char out[1100];
    const char *home = el_game_config_home();
    size_t home_len = strlen(home);
    const char *tail;

    if (home_len > 1 && !strncmp(path, home, home_len) && (path[home_len] == '/' || !path[home_len]))
    {
        snprintf(out, sizeof(out), "~%s", path + home_len);
    }
    else
    {
        snprintf(out, sizeof(out), "%s", path);
    }

    if (el_game_gui_text_width(out, FONT) <= width)
    {
        return out;
    }

    tail = out;

    while (*tail && el_game_gui_text_width(TextFormat("...%s", tail), FONT) > width)
    {
        tail++;
    }

    return TextFormat("...%s", tail);
}

static struct el_game_skin_color *skin_color(int index)
{
    struct el_game_skin *skin = el_game_skin_edit();

    switch (index)
    {
    case 0: return &skin->background;
    case 1: return &skin->lane;
    case 2: return &skin->lane_line;
    case 3: return &skin->judge_line;
    case 4: return &skin->accent;
    case 5: return &skin->panel;
    case 19: return &skin->fast;
    case 20: return &skin->slow;
    }

    if (index >= 6 + EL_GAME_SKIN_LANES)
    {
        return &skin->judges[index - 6 - EL_GAME_SKIN_LANES];
    }

    return &skin->notes[index - 6];
}

static int skin_lanes_width(const struct el_game_skin *skin)
{
    return el_game_skin_lanes_width(skin);
}

static void skin_save(void)
{
    if (!skin_dirty)
    {
        return;
    }

    if (el_game_skin_save())
    {
        message_show("could not save the skin");
        return;
    }

    skin_dirty = 0;
    message_good(TextFormat("skin %s saved", el_game_skin_get()->name));
}

static int item_count(void)
{
    switch (tab)
    {
    case TAB_GAMEPLAY: return GAMEPLAY_COUNT;
    case TAB_DISPLAY: return DISPLAY_COUNT;
    case TAB_KEYS: return EL_GAME_KEYMAP_SLOTS;
    case TAB_SKIN: return SKIN_COUNT;
    }

    return config->folder_count + 1;
}

static int rows_count(void)
{
    return browsing ? browse_count + 2 : item_count();
}

static int row_kind(int item)
{
    switch (tab)
    {
    case TAB_GAMEPLAY: return item == GAMEPLAY_AUDIO || item == GAMEPLAY_INPUT ? KIND_CHOICE : KIND_RANGE;
    case TAB_DISPLAY: return item == DISPLAY_FULLSCREEN || item == DISPLAY_SHOW_FPS ? KIND_SWITCH : KIND_CHOICE;
    case TAB_KEYS: return KIND_KEY;
    case TAB_MUSIC: return item < config->folder_count ? KIND_FOLDER : KIND_ADD;
    }

    if (item == SKIN_H_SKIN || item == SKIN_H_LAYOUT || item == SKIN_H_PLAY || item == SKIN_H_SELECT || item == SKIN_H_COLORS || item == SKIN_H_FILES || item == SKIN_H_SAVE)
    {
        return KIND_HEADER;
    }

    if (item >= SKIN_FILE && item < SKIN_FILE + EL_GAME_SKIN_FILES)
    {
        return KIND_FILE;
    }

    if (item == SKIN_CURRENT || item == SKIN_ALIGN || item == SKIN_SCRATCH_SIDE || item == SKIN_FAST_SLOW || item == SKIN_NOTE_TINT || item == SKIN_DECK || item == SKIN_SELECT_STYLE || item == SKIN_HUD || item == SKIN_BGA)
    {
        return KIND_CHOICE;
    }

    if (item == SKIN_IMPORT)
    {
        return KIND_ADD;
    }

    if (item >= SKIN_COLOR && item < SKIN_SAVE)
    {
        return KIND_COLOR;
    }

    return item >= SKIN_SAVE ? KIND_ACTION : KIND_RANGE;
}

static int row_range(int item, struct range *r)
{
    struct el_game_skin *skin = el_game_skin_edit();

    if (tab == TAB_GAMEPLAY && item == GAMEPLAY_OFFSET)
    {
        *r = (struct range){ &config->offset_ms, -OFFSET_MAX, OFFSET_MAX, 1, 10, "%+d ms" };
        return 1;
    }

    if (tab == TAB_GAMEPLAY && item == GAMEPLAY_SPEED)
    {
        *r = (struct range){ &config->scroll_speed, SPEED_MIN, SPEED_MAX, 50, 250, "%d" };
        return 1;
    }

    if (tab == TAB_GAMEPLAY && item == GAMEPLAY_VOLUME_MASTER)
    {
        *r = (struct range){ &config->volume_master, 0, VOLUME_MAX, 5, 20, "%d %%" };
        return 1;
    }

    if (tab == TAB_GAMEPLAY && item == GAMEPLAY_VOLUME_MUSIC)
    {
        *r = (struct range){ &config->volume_music, 0, VOLUME_MAX, 5, 20, "%d %%" };
        return 1;
    }

    if (tab == TAB_GAMEPLAY && item == GAMEPLAY_VOLUME_SFX)
    {
        *r = (struct range){ &config->volume_sfx, 0, VOLUME_MAX, 5, 20, "%d %%" };
        return 1;
    }

    if (tab != TAB_SKIN)
    {
        return 0;
    }

    switch (item)
    {
    case SKIN_LANES_X:
        *r = (struct range){ &skin->lanes_x, 0, SCREEN_W - skin_lanes_width(skin), 10, 50, "%d px" };
        return 1;
    case SKIN_SCRATCH_WIDTH:
        *r = (struct range){ &skin->scratch_width, 20, 200, 2, 10, "%d px" };
        return 1;
    case SKIN_KEY_WIDTH:
        *r = (struct range){ &skin->key_width, 20, 150, 2, 10, "%d px" };
        return 1;
    case SKIN_JUDGE_Y:
        *r = (struct range){ &skin->judge_y, 120, 660, 5, 25, "%d px" };
        return 1;
    case SKIN_NOTE_HEIGHT:
        *r = (struct range){ &skin->note_height, 2, 40, 1, 5, "%d px" };
        return 1;
    case SKIN_LANE_GAP:
        *r = (struct range){ &skin->lane_gap, 0, 40, 1, 5, "%d px" };
        return 1;
    case SKIN_BEAM_HEIGHT:
        *r = (struct range){ &skin->beam_height, 0, 600, 10, 50, "%d px" };
        return 1;
    case SKIN_BEAM_ALPHA:
        *r = (struct range){ &skin->beam_alpha, 0, 255, 5, 25, "%d" };
        return 1;
    case SKIN_JUDGE_TEXT_Y:
        *r = (struct range){ &skin->judge_text_y, 20, 560, 5, 25, "%d px" };
        return 1;
    case SKIN_JUDGE_SIZE:
        *r = (struct range){ &skin->judge_size, 12, 96, 2, 8, "%d px" };
        return 1;
    case SKIN_GAUGE_Y:
        *r = (struct range){ &skin->gauge_y, 10, 260, 2, 10, "%d px" };
        return 1;
    case SKIN_BG_DIM:
        *r = (struct range){ &skin->background_dim, 0, 255, 5, 25, "%d" };
        return 1;
    case SKIN_BOMB_SIZE:
        *r = (struct range){ &skin->bomb_size, 0, 300, 10, 50, "%d %%" };
        return 1;
    case SKIN_BOMB_TIME:
        *r = (struct range){ &skin->bomb_time, 80, 1000, 20, 100, "%d ms" };
        return 1;
    case SKIN_BLUE_WIDTH:
        *r = (struct range){ &skin->blue_width, 0, 150, 2, 10, skin->blue_width ? "%d px" : "same" };
        return 1;
    case SKIN_DECK_HEIGHT:
        *r = (struct range){ &skin->deck_height, 30, 220, 5, 25, "%d px" };
        return 1;
    case SKIN_LANE_COVER:
        *r = (struct range){ &skin->lane_cover, 0, 80, 1, 10, "%d %%" };
        return 1;
    case SKIN_BAR_HEIGHT:
        *r = (struct range){ &skin->bar_height, 36, 90, 2, 10, "%d px" };
        return 1;
    case SKIN_BGA_DIM:
        *r = (struct range){ &skin->bga_dim, 0, 255, 5, 25, "%d" };
        return 1;
    case SKIN_SOUND_VOLUME:
        *r = (struct range){ &skin->sound_volume, 0, 100, 5, 20, "%d %%" };
        return 1;
    }

    return 0;
}

static void range_set(int item, int value)
{
    struct range r;
    struct el_game_skin *skin = el_game_skin_edit();

    if (!row_range(item, &r))
    {
        return;
    }

    *r.value = clamp_int(value, r.min, r.max);

    if (tab == TAB_GAMEPLAY)
    {
        el_game_gui_speed(config->scroll_speed);
    }

    if (tab == TAB_SKIN)
    {
        if (item == SKIN_LANES_X)
        {
            skin->lanes_align = EL_GAME_SKIN_ALIGN_CUSTOM;
        }

        el_game_skin_align(skin);
        skin->lanes_x = clamp_int(skin->lanes_x, 0, SCREEN_W - skin_lanes_width(skin));
        skin_dirty = 1;
    }
}

static void range_step(int item, int dir)
{
    struct range r;

    if (row_range(item, &r))
    {
        range_set(item, *r.value + dir * (shift_down() ? r.big : r.step));
    }
}

static void color_set(int item, int ch, int value)
{
    struct el_game_skin_color *c = skin_color(item - SKIN_COLOR);
    unsigned char *v[4] = { &c->r, &c->g, &c->b, &c->a };

    *v[ch] = (unsigned char)clamp_int(value, 0, 255);
    skin_dirty = 1;
}

static int color_get(int item, int ch)
{
    struct el_game_skin_color *c = skin_color(item - SKIN_COLOR);
    int v[4] = { c->r, c->g, c->b, c->a };

    return v[ch];
}

static void display_apply(void)
{
    el_game_gui_display(config->fps, config->sharp, config->show_fps);
}

static void skin_switch(int dir)
{
    char (*names)[64] = NULL;
    int count = el_game_skin_list(&names);
    int current = 0;

    skin_save();

    for (int i = 0; i < count; i++)
    {
        if (!strcmp(names[i], config->skin))
        {
            current = i;
        }
    }

    if (count > 0)
    {
        current = (current + dir + count) % count;
        snprintf(config->skin, sizeof(config->skin), "%s", names[current]);
        el_game_skin_load(config->skin);
        el_game_gui_skin_apply();
    }

    free(names);
}

static void display_change(int item, int dir)
{
    switch (item)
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
    case DISPLAY_SKIN:
        skin_switch(dir);
        return;
    }

    display_apply();
}

static void choice_change(int item, int dir)
{
    if (tab == TAB_GAMEPLAY && item == GAMEPLAY_INPUT)
    {
        config->input = config->input == EL_GAME_INPUT_WINDOW ? EL_GAME_INPUT_EVDEV : EL_GAME_INPUT_WINDOW;
    }
    else if (tab == TAB_GAMEPLAY)
    {
        config->exclusive = !config->exclusive;
    }
    else if (tab == TAB_SKIN && item == SKIN_ALIGN)
    {
        struct el_game_skin *skin = el_game_skin_edit();
        int align = skin->lanes_align == EL_GAME_SKIN_ALIGN_CUSTOM ? (dir > 0 ? 0 : 4) : skin->lanes_align;

        align += dir;
        skin->lanes_align = align < EL_GAME_SKIN_ALIGN_LEFT ? EL_GAME_SKIN_ALIGN_RIGHT : align > EL_GAME_SKIN_ALIGN_RIGHT ? EL_GAME_SKIN_ALIGN_LEFT : align;
        el_game_skin_align(skin);
        skin_dirty = 1;
    }
    else if (tab == TAB_SKIN && item == SKIN_FAST_SLOW)
    {
        el_game_skin_edit()->show_fast_slow = !el_game_skin_get()->show_fast_slow;
        skin_dirty = 1;
    }
    else if (tab == TAB_SKIN && item == SKIN_BGA)
    {
        el_game_skin_edit()->bga_show = !el_game_skin_get()->bga_show;
        skin_dirty = 1;
    }
    else if (tab == TAB_SKIN && item == SKIN_HUD)
    {
        el_game_skin_edit()->hud_style = !el_game_skin_get()->hud_style;
        skin_dirty = 1;
    }
    else if (tab == TAB_SKIN && item == SKIN_SELECT_STYLE)
    {
        el_game_skin_edit()->select_style = (el_game_skin_get()->select_style + 1) % 3;
        skin_dirty = 1;
    }
    else if (tab == TAB_SKIN && item == SKIN_DECK)
    {
        el_game_skin_edit()->deck_style = !el_game_skin_get()->deck_style;
        skin_dirty = 1;
    }
    else if (tab == TAB_SKIN && item == SKIN_NOTE_TINT)
    {
        el_game_skin_edit()->note_tint = !el_game_skin_get()->note_tint;
        skin_dirty = 1;
    }
    else if (tab == TAB_SKIN && item == SKIN_CURRENT)
    {
        skin_switch(dir);
        skin_dirty = 0;
    }
    else if (tab == TAB_SKIN)
    {
        el_game_skin_edit()->scratch_right = !el_game_skin_get()->scratch_right;
        el_game_skin_align(el_game_skin_edit());
        skin_dirty = 1;
    }
    else
    {
        display_change(item, dir);
    }
}

static void item_change(int item, int dir)
{
    switch (row_kind(item))
    {
    case KIND_RANGE:
        range_step(item, dir);
        break;
    case KIND_CHOICE:
    case KIND_SWITCH:
        choice_change(item, dir);
        break;
    case KIND_COLOR:
        color_set(item, channel, color_get(item, channel) + dir * (shift_down() ? 25 : 5));
        break;
    }
}

static const char *key_pretty(const char *name)
{
    static const char *names[][2] = {
        { "LEFTSHIFT", "Left Shift" }, { "RIGHTSHIFT", "Right Shift" },
        { "LEFTCTRL", "Left Ctrl" }, { "RIGHTCTRL", "Right Ctrl" },
        { "LEFTALT", "Left Alt" }, { "RIGHTALT", "Right Alt" },
        { "SPACE", "Space" }, { "ENTER", "Enter" }, { "TAB", "Tab" },
        { "COMMA", "," }, { "DOT", "." }, { "SLASH", "/" }, { "SEMICOLON", ";" }, { "APOSTROPHE", "'" },
        { "LEFTBRACE", "[" }, { "RIGHTBRACE", "]" },
        { "UP", "Up" }, { "DOWN", "Down" }, { "LEFT", "Left" }, { "RIGHT", "Right" },
    };

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
    {
        if (!strcmp(name, names[i][0]))
        {
            return names[i][1];
        }
    }

    return name;
}

static void capture_begin(int item)
{
    selected = item;
    capture_start = GetTime();
    el_lib_async_atomic_set(&captured, -1);
    el_lib_async_atomic_set(&capturing, 1);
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
        message_good(TextFormat("%s is now %s", key_labels[selected], key_pretty(name)));
    }
    else
    {
        message_show("that key can't be used, nothing changed");
    }
}

struct browse_job {
    char                path[1024];
    char                pick[256];
    int                 mode;
    int                 target;
    unsigned            generation;
    int                 count;
    char                names[BROWSE_MAX][256];
    char                is_file[BROWSE_MAX];
    char                is_skin[BROWSE_MAX];
};

static struct browse_job job;
static struct el_lib_async browse_task;
static int browse_running;
static int browse_queued;
static char queued_path[1024];
static char queued_pick[256];
static unsigned browse_generation;

static int ext_is(const char *name, const char *const *list)
{
    const char *dot = strrchr(name, '.');

    for (int i = 0; dot && list[i]; i++)
    {
        if (!strcasecmp(dot, list[i]))
        {
            return 1;
        }
    }

    return 0;
}

static int file_wanted(const struct browse_job *j, const char *name)
{
    static const char *const images[] = { ".png", ".jpg", ".jpeg", ".bmp", ".tga", ".qoi", NULL };
    static const char *const fonts[] = { ".ttf", ".otf", NULL };
    static const char *const sounds[] = { ".wav", ".ogg", ".flac", NULL };

    if (el_game_skin_file_is_sound(j->target))
    {
        return ext_is(name, sounds);
    }

    return ext_is(name, j->target == EL_GAME_SKIN_FILE_FONT ? fonts : images);
}

static int entry_compare(const void *a, const void *b)
{
    return strcasecmp(a, b);
}

static int browse_run(void *arg)
{
    struct browse_job *j = arg;
    struct dirent *entry;
    DIR *d = opendir(j->path);
    int dirs;

    j->count = 0;

    if (!d)
    {
        return 0;
    }

    for (int files = 0; files < 2; files++)
    {
        int start = j->count;

        if (files && j->mode != BROWSE_FILE)
        {
            break;
        }

        rewinddir(d);

        while (j->count < BROWSE_MAX && (entry = readdir(d)))
        {
            char full[1400];
            struct stat st;
            int dir;

            if (entry->d_name[0] == '.' || strlen(entry->d_name) >= sizeof(j->names[0]))
            {
                continue;
            }

            snprintf(full, sizeof(full), "%s/%s", strcmp(j->path, "/") ? j->path : "", entry->d_name);
            dir = !stat(full, &st) && S_ISDIR(st.st_mode);

            if (files ? dir || !file_wanted(j, entry->d_name) : !dir)
            {
                continue;
            }

            j->is_file[j->count] = (char)files;
            snprintf(j->names[j->count++], sizeof(j->names[0]), "%s", entry->d_name);
        }

        qsort(j->names[start], (size_t)(j->count - start), sizeof(j->names[0]), entry_compare);

        for (int k = start; k < j->count; k++)
        {
            j->is_file[k] = (char)files;
        }
    }

    closedir(d);
    dirs = j->mode == BROWSE_SKIN ? j->count : 0;

    for (int k = 0; k < j->count; k++)
    {
        char ini[1400];

        snprintf(ini, sizeof(ini), "%s/%s/skin.ini", strcmp(j->path, "/") ? j->path : "", j->names[k]);
        j->is_skin[k] = (char)(k < dirs && !j->is_file[k] && !access(ini, R_OK));
    }

    return 0;
}

static void browse_start(const char *path, const char *pick)
{
    snprintf(job.path, sizeof(job.path), "%.1000s", path);
    snprintf(job.pick, sizeof(job.pick), "%s", pick ? pick : "");
    job.mode = browse_mode;
    job.target = browse_target;
    job.generation = browse_generation;
    browse_running = !el_lib_async_start(&browse_task, browse_run, &job);

    if (!browse_running)
    {
        browse_run(&job);
        browse_running = 1;
        browse_task.started = 0;
    }
}

static void browse_load(const char *path, const char *pick)
{
    browse_generation++;

    if (browse_running)
    {
        snprintf(queued_path, sizeof(queued_path), "%.1000s", path);
        snprintf(queued_pick, sizeof(queued_pick), "%s", pick ? pick : "");
        browse_queued = 1;
        return;
    }

    browse_start(path, pick);
}

static void browse_install(void)
{
    snprintf(browse_path, sizeof(browse_path), "%s", job.path);
    browse_count = job.count;
    memcpy(browse_names, job.names, sizeof(job.names[0]) * (size_t)job.count);
    memcpy(browse_is_file, job.is_file, (size_t)job.count);
    memcpy(browse_is_skin, job.is_skin, (size_t)job.count);
    selected = 0;
    scroll = 0;
    anim_snap = 1;

    for (int i = 0; job.pick[0] && i < browse_count; i++)
    {
        if (!strcmp(browse_names[i], job.pick))
        {
            selected = i + 2;
            follow = 1;
        }
    }
}

static void browse_poll(void)
{
    if (!browse_running || (browse_task.started && !el_lib_async_done(&browse_task)))
    {
        return;
    }

    if (browse_task.started)
    {
        el_lib_async_wait(&browse_task);
    }

    browse_running = 0;

    if (browsing && job.generation == browse_generation)
    {
        browse_install();
    }

    if (browse_queued)
    {
        browse_queued = 0;
        browse_start(queued_path, queued_pick);
    }
}

static void browse_wait(void)
{
    browse_queued = 0;

    while (browse_running)
    {
        if (browse_task.started)
        {
            el_lib_async_wait(&browse_task);
        }

        browse_running = 0;
    }
}

static int browse_loading(void)
{
    return browse_running || browse_queued;
}

static void browse_open(int mode)
{
    char start[1024];
    char *slash;

    browse_mode = mode;
    snprintf(start, sizeof(start), "%s", el_game_config_home());

    if (mode == BROWSE_FILE && DirectoryExists(TextFormat("%s/Pictures", start)) && browse_target != EL_GAME_SKIN_FILE_FONT)
    {
        snprintf(start, sizeof(start), "%s/Pictures", el_game_config_home());
    }

    if (mode == BROWSE_MUSIC && config->folder_count && DirectoryExists(config->folders[config->folder_count - 1]))
    {
        snprintf(start, sizeof(start), "%s", config->folders[config->folder_count - 1]);
        slash = strrchr(start, '/');

        if (slash && slash != start)
        {
            *slash = '\0';
        }
    }

    browsing = 1;
    browse_count = 0;
    snprintf(browse_path, sizeof(browse_path), "%.1000s", start);
    browse_load(start, NULL);
}

static void browse_close(void)
{
    browse_generation++;
    browsing = 0;
    selected = browse_mode == BROWSE_FILE ? SKIN_FILE + browse_target : browse_mode == BROWSE_SKIN ? SKIN_IMPORT : config->folder_count;
    scroll = 0;
    follow = 1;
}

static void browse_up(void)
{
    char path[1024];
    char child[256];
    char *slash;

    snprintf(path, sizeof(path), "%s", browse_path);
    slash = strrchr(path, '/');

    if (!slash || !strcmp(path, "/"))
    {
        return;
    }

    snprintf(child, sizeof(child), "%s", slash + 1);

    if (slash == path)
    {
        path[1] = '\0';
    }
    else
    {
        *slash = '\0';
    }

    browse_load(path, child);
}

static void skin_import(const char *path)
{
    char name[64];
    int err;

    skin_save();
    err = el_game_skin_import(path, name, sizeof(name));

    if (err == EL_GAME_SKIN_NOT_FOUND)
    {
        message_show("there is no skin.ini here, open the skin's own folder");
        return;
    }

    if (err)
    {
        message_show("could not copy the skin");
        return;
    }

    snprintf(config->skin, sizeof(config->skin), "%s", name);
    el_game_skin_load(config->skin);
    el_game_gui_skin_apply();
    skin_dirty = 0;
    message_good(TextFormat("skin %s loaded", name));
    browse_close();
}

static void browse_add(void)
{
    if (browse_mode == BROWSE_SKIN)
    {
        skin_import(browse_path);
        return;
    }

    if (el_game_config_folder_add(config, browse_path))
    {
        message_show(config->folder_count >= EL_GAME_CONFIG_FOLDERS ? "the list is full (8 folders)" : "this folder is already in the list");
        return;
    }

    message_good(TextFormat("added %s", path_fit(browse_path, 900)));
    browse_close();
}

static void file_pick(const char *path)
{
    if (el_game_skin_take_file(browse_target, path))
    {
        message_show("could not copy that file into the skin");
        return;
    }

    el_game_gui_skin_apply();
    skin_dirty = 1;
    message_good(path && path[0] ? TextFormat("%s: %s", file_labels[browse_target], GetFileName(path)) : TextFormat("%s cleared", file_labels[browse_target]));
    browse_close();
}

static void browse_enter(int row)
{
    char path[1100];

    if (row == 0 && browse_mode == BROWSE_FILE)
    {
        file_pick("");
        return;
    }

    if (row == 0)
    {
        browse_add();
        return;
    }

    if (row == 1)
    {
        browse_up();
        return;
    }

    if (!strcmp(browse_path, "/"))
    {
        snprintf(path, sizeof(path), "/%s", browse_names[row - 2]);
    }
    else
    {
        snprintf(path, sizeof(path), "%s/%s", browse_path, browse_names[row - 2]);
    }

    if (browse_is_file[row - 2])
    {
        file_pick(path);
        return;
    }

    browse_load(path, NULL);
}

static void typing_start(void)
{
    typed[0] = '\0';
    typing = 1;

    while (GetCharPressed() > 0)
    {
    }
}

static void skin_commit(void)
{
    switch (el_game_skin_save_as(typed))
    {
    case 0:
        snprintf(config->skin, sizeof(config->skin), "%s", typed);
        skin_dirty = 0;
        typing = 0;
        message_good(TextFormat("saved as new skin %s", typed));
        break;
    case EL_GAME_SKIN_BAD_NAME:
        message_show("use only letters, numbers, - and _");
        break;
    case EL_GAME_SKIN_EXISTS:
        message_show("a skin with that name already exists");
        break;
    default:
        message_show("could not save the skin");
    }
}

static void action(int item)
{
    switch (item)
    {
    case SKIN_SAVE:
        skin_dirty = 1;
        skin_save();
        break;
    case SKIN_SAVE_AS:
        selected = item;
        typing_start();
        break;
    case SKIN_RELOAD:
        el_game_skin_load(config->skin);
        el_game_gui_skin_apply();
        skin_dirty = 0;
        message_good("changes thrown away, skin reloaded");
        break;
    }
}

static void folder_remove(int item)
{
    el_game_config_folder_remove(config, item);
    selected = clamp_int(selected, 0, config->folder_count);
    message_good("folder removed from the list");
}

static void item_enter(int item)
{
    switch (row_kind(item))
    {
    case KIND_KEY:
        capture_begin(item);
        break;
    case KIND_ADD:
        browse_open(tab == TAB_SKIN ? BROWSE_SKIN : BROWSE_MUSIC);
        break;
    case KIND_FILE:
        browse_target = item - SKIN_FILE;
        browse_open(BROWSE_FILE);
        break;
    case KIND_ACTION:
        action(item);
        break;
    case KIND_COLOR:
        channel = (channel + 1) % 4;
        break;
    case KIND_CHOICE:
    case KIND_SWITCH:
        item_change(item, 1);
        break;
    }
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
        skin_commit();
    }
}

static int is_header(int item)
{
    return !browsing && row_kind(item) == KIND_HEADER;
}

static void list_keys(int count)
{
    int dir = pressed_or_repeat(KEY_DOWN) ? 1 : pressed_or_repeat(KEY_UP) ? -1 : 0;

    if (!dir)
    {
        return;
    }

    do
    {
        selected = (selected + dir + count) % count;
    }
    while (is_header(selected));

    follow = 1;
}

static void browse_update(void)
{
    if (browse_loading())
    {
        return;
    }

    list_keys(rows_count());

    if (IsKeyPressed(KEY_ENTER))
    {
        browse_enter(selected);
    }

    if (pressed_or_repeat(KEY_BACKSPACE))
    {
        browse_up();
    }
}

static void menu_update(void)
{
    if (IsKeyPressed(KEY_TAB))
    {
        tab = (tab + (shift_down() ? TAB_COUNT - 1 : 1)) % TAB_COUNT;
        selected = 0;
        scroll = 0;
        return;
    }

    list_keys(item_count());

    if (pressed_or_repeat(KEY_RIGHT))
    {
        item_change(selected, 1);
    }

    if (pressed_or_repeat(KEY_LEFT))
    {
        item_change(selected, -1);
    }

    if (tab == TAB_MUSIC && selected < config->folder_count && IsKeyPressed(KEY_DELETE))
    {
        folder_remove(selected);
    }

    if (IsKeyPressed(KEY_ENTER))
    {
        item_enter(selected);
    }
}

static const char *item_label(int item)
{
    static const char *gameplay[GAMEPLAY_COUNT] = { "Judge offset", "Scroll speed", "Audio", "Input", "Master volume", "Music volume", "Menu sound volume" };
    static const char *display[DISPLAY_COUNT] = { "Fullscreen", "FPS limit", "Scaling", "Show FPS", "Skin" };

    switch (tab)
    {
    case TAB_GAMEPLAY: return gameplay[item];
    case TAB_DISPLAY: return display[item];
    case TAB_KEYS: return key_labels[item];
    case TAB_MUSIC: return item < config->folder_count ? TextFormat("Folder %d", item + 1) : "Add a folder";
    }

    if (item >= SKIN_COLOR && item < SKIN_COLOR + SKIN_COLORS)
    {
        return color_labels[item - SKIN_COLOR];
    }

    if (item >= SKIN_FILE && item < SKIN_FILE + EL_GAME_SKIN_FILES)
    {
        return file_labels[item - SKIN_FILE];
    }

    switch (item)
    {
    case SKIN_H_SKIN: return "Skin";
    case SKIN_CURRENT: return "Loaded skin";
    case SKIN_IMPORT: return "Load skin";
    case SKIN_H_LAYOUT: return "Layout";
    case SKIN_ALIGN: return "Lane position";
    case SKIN_LANES_X: return "Lanes X";
    case SKIN_SCRATCH_SIDE: return "Scratch side";
    case SKIN_SCRATCH_WIDTH: return "Scratch width";
    case SKIN_KEY_WIDTH: return "White key width";
    case SKIN_BLUE_WIDTH: return "Blue key width";
    case SKIN_DECK: return "Key area";
    case SKIN_DECK_HEIGHT: return "Key area height";
    case SKIN_LANE_COVER: return "Lane cover";
    case SKIN_HUD: return "Play HUD";
    case SKIN_BGA: return "BGA";
    case SKIN_BGA_DIM: return "BGA dim";
    case SKIN_H_SELECT: return "Song select";
    case SKIN_SELECT_STYLE: return "Song list style";
    case SKIN_BAR_HEIGHT: return "Wheel bar height";
    case SKIN_SOUND_VOLUME: return "Sound effect volume";
    case SKIN_H_FILES: return "Images, sounds and font";
    case SKIN_LANE_GAP: return "Lane gap";
    case SKIN_JUDGE_Y: return "Judge line Y";
    case SKIN_NOTE_HEIGHT: return "Note height";
    case SKIN_H_PLAY: return "Play screen";
    case SKIN_BEAM_HEIGHT: return "Key beam height";
    case SKIN_BEAM_ALPHA: return "Key beam opacity";
    case SKIN_JUDGE_TEXT_Y: return "Judge text height";
    case SKIN_JUDGE_SIZE: return "Judge text size";
    case SKIN_FAST_SLOW: return "FAST / SLOW";
    case SKIN_GAUGE_Y: return "Gauge distance";
    case SKIN_BG_DIM: return "Background dim";
    case SKIN_BOMB_SIZE: return "Hit effect size";
    case SKIN_BOMB_TIME: return "Hit effect length";
    case SKIN_H_COLORS: return "Colors";
    case SKIN_NOTE_TINT: return "Image coloring";
    case SKIN_H_SAVE: return "Save";
    }

    switch (item)
    {
    case SKIN_SAVE: return "Save skin";
    case SKIN_SAVE_AS: return "Save as new skin...";
    }

    return "Undo changes";
}

static const char *choice_value(int item)
{
    static const char *fps_names[EL_GAME_FPS_COUNT] = { "VSync", "Monitor", "120 FPS", "144 FPS", "240 FPS", "Unlimited" };

    if (tab == TAB_GAMEPLAY && item == GAMEPLAY_INPUT)
    {
        return config->input == EL_GAME_INPUT_WINDOW ? "Window" : "Evdev";
    }

    if (tab == TAB_GAMEPLAY)
    {
        return config->exclusive ? "Exclusive" : "Shared";
    }

    if (tab == TAB_SKIN)
    {
        if (item == SKIN_FAST_SLOW)
        {
            return el_game_skin_get()->show_fast_slow ? "Shown" : "Hidden";
        }

        if (item == SKIN_BGA)
        {
            return el_game_skin_get()->bga_show ? "Shown" : "Hidden";
        }

        if (item == SKIN_HUD)
        {
            return el_game_skin_get()->hud_style ? "Cabinet" : "Simple";
        }

        if (item == SKIN_SELECT_STYLE)
        {
            return el_game_skin_get()->select_style == EL_GAME_SKIN_SELECT_CABINET ? "Cabinet" : el_game_skin_get()->select_style ? "Wheel" : "Panels";
        }

        if (item == SKIN_DECK)
        {
            return el_game_skin_get()->deck_style ? "Turntable and keys" : "Light bars";
        }

        if (item == SKIN_NOTE_TINT)
        {
            return el_game_skin_get()->note_tint ? "Note colors" : "Image colors";
        }

        if (item == SKIN_ALIGN)
        {
            return capital(el_game_skin_align_name(el_game_skin_get()->lanes_align));
        }

        return item == SKIN_CURRENT ? config->skin : el_game_skin_get()->scratch_right ? "Right" : "Left";
    }

    switch (item)
    {
    case DISPLAY_FPS: return fps_names[config->fps];
    case DISPLAY_SCALING: return config->sharp ? "Sharp" : "Smooth";
    }

    return config->skin;
}

static int switch_value(int item)
{
    return item == DISPLAY_FULLSCREEN ? config->fullscreen : config->show_fps;
}

static const char *row_desc(void)
{
    static const char *gameplay[GAMEPLAY_COUNT] = {
        "Shifts the judgement timing to make up for audio and keyboard delay.",
        "How fast notes fall. Higher values spread the notes further apart.",
        "EXCLUSIVE: lowest delay, desktop sound plays through the game. SHARED: normal output. Needs a restart.",
        "EVDEV: reads the keyboard directly, exact key timing. WINDOW: keys from the game window, timing per frame, no device access. Needs a restart.",
        "Volume of everything the game plays. Does not change the system volume.",
        "Volume of the song's keysounds and background music.",
        "Volume of the menu sounds, on top of the skin's sound effect volume.",
    };
    static const char *display[DISPLAY_COUNT] = {
        "Borderless fullscreen. F11 switches it anywhere in the game.",
        "Frame rate limit. MONITOR matches your screen's refresh rate.",
        "How the background image is scaled. SMOOTH is softer, SHARP keeps more detail.",
        "Shows the frame rate on the play screen.",
        "How the game looks. Edit the selected skin in the SKIN tab.",
    };

    if (browsing && browse_mode == BROWSE_FILE)
    {
        return "Click a file to use it, or open folders to find one. BACKSPACE goes up.";
    }

    if (browsing && browse_mode == BROWSE_SKIN)
    {
        return "Folders with a skin have a Load button. Or open one and click Load this skin.";
    }

    if (browsing)
    {
        return "Click a folder to open it, then click Add this folder. BACKSPACE goes up.";
    }

    switch (tab)
    {
    case TAB_GAMEPLAY: return gameplay[selected];
    case TAB_DISPLAY: return display[selected];
    case TAB_KEYS:
        return key_slots[selected] == EL_GAME_KEYMAP_SCRATCH_SUB
            ? "A second key for the scratch lane, for example for the other hand."
            : "Click the key button (or press ENTER), then press the new key.";
    case TAB_MUSIC:
        return selected < config->folder_count
            ? "The song list looks for charts in this folder. Remove takes it off the list."
            : "Pick a folder with BMS charts in a folder browser.";
    }

    switch (selected)
    {
    case SKIN_CURRENT: return "The skin in use. Changes below edit this skin.";
    case SKIN_IMPORT: return "Load a skin from any folder (for example a download). It is copied to your skins.";
    case SKIN_ALIGN: return "Where the note lanes sit: left, center or right. Dragging Lanes X makes it custom.";
    case SKIN_LANES_X: return "Distance of the lanes from the left edge of the screen.";
    case SKIN_SCRATCH_SIDE: return "Which side the scratch lane is on.";
    case SKIN_SCRATCH_WIDTH: return "Width of the scratch lane.";
    case SKIN_KEY_WIDTH: return "Width of the white key lanes (keys 1, 3, 5, 7).";
    case SKIN_BLUE_WIDTH: return "Width of the blue key lanes (keys 2, 4, 6). At 0 they match the white keys.";
    case SKIN_DECK: return "Under the judge line: simple light bars, or a turntable and key caps that light up.";
    case SKIN_DECK_HEIGHT: return "Height of the area under the judge line.";
    case SKIN_LANE_COVER: return "Hides the top part of the lanes, so notes appear later (like SUDDEN+).";
    case SKIN_BGA: return "Show the chart's background images (BGA) next to the lanes.";
    case SKIN_BGA_DIM: return "Darkens the BGA so it is less distracting.";
    case SKIN_HUD: return "Simple: text panel. Cabinet: metal lane frame, LED score bar with the gauge, outlined judge text.";
    case SKIN_SELECT_STYLE: return "Panels: a plain list. Wheel: the selected song stays in the middle and the list rolls past. Cabinet: arcade style song info and a straight song wheel.";
    case SKIN_BAR_HEIGHT: return "Height of each song bar in the wheel.";
    case SKIN_SOUND_VOLUME: return "Volume of the song select sounds (move, gauge, start, settings). 0 turns them off.";
    case SKIN_LANE_GAP: return "Space between the lanes.";
    case SKIN_JUDGE_Y: return "Height of the judge line. Higher numbers put it lower.";
    case SKIN_NOTE_HEIGHT: return "Thickness of the notes.";
    case SKIN_BEAM_HEIGHT: return "How far up the light reaches when you press a key. 0 turns it off.";
    case SKIN_BEAM_ALPHA: return "How bright the key light is.";
    case SKIN_JUDGE_TEXT_Y: return "How far above the judge line PGREAT / GREAT and the combo appear.";
    case SKIN_JUDGE_SIZE: return "Size of the PGREAT / GREAT text.";
    case SKIN_FAST_SLOW: return "Show FAST / SLOW and the timing in ms under the judge text.";
    case SKIN_GAUGE_Y: return "How far below the judge line the gauge sits.";
    case SKIN_BG_DIM: return "Darkens the background image so notes are easier to see.";
    case SKIN_BOMB_SIZE: return "Size of the flash when you hit a note. 0 turns it off.";
    case SKIN_BOMB_TIME: return "How long the hit flash lasts.";
    case SKIN_NOTE_TINT: return "Note colors: images are tinted with the note colors. Image colors: drawn as they are.";
    }

    if (selected >= SKIN_FILE && selected < SKIN_FILE + EL_GAME_SKIN_FILES)
    {
        if (el_game_skin_file_is_sound(selected - SKIN_FILE))
        {
            return "A .wav, .ogg or .flac sound for song select. Without one, a built-in sound plays.";
        }

        return selected == SKIN_FILE + EL_GAME_SKIN_FILE_FONT
            ? "A .ttf or .otf font for all text. It is copied into the skin folder."
            : "An image file. It is copied into the skin folder, so the skin keeps working anywhere.";
    }

    if (selected == SKIN_COLOR + 5)
    {
        return "Background of the menu panels. Lower A to see more of the background image.";
    }

    if (selected == SKIN_COLOR + 4)
    {
        return "Highlight color for menus: selection, sliders, switches and tabs.";
    }

    if (selected >= SKIN_COLOR && selected < SKIN_COLOR + SKIN_COLORS)
    {
        return "Drag the sliders. A is opacity: 0 is see-through, 255 is solid.";
    }

    switch (selected)
    {
    case SKIN_SAVE: return "Writes the changes to this skin. Leaving settings saves too.";
    case SKIN_SAVE_AS: return "Saves a copy as a new skin, with its own background and font.";
    }

    return "Throws away the changes you haven't saved.";
}

static const char *help_text(void)
{
    if (el_lib_async_atomic_get(&capturing))
    {
        return "press the new key on your keyboard   ESC cancel";
    }

    if (typing)
    {
        return "type a name (letters, numbers, - _)   ENTER save   ESC cancel";
    }

    if (browsing)
    {
        return "mouse: click   keys: UP/DOWN  ENTER open  BACKSPACE up  ESC cancel";
    }

    return "mouse: click, drag, wheel   keys: UP/DOWN  LEFT/RIGHT  ENTER  TAB  ESC save and back";
}

static void range_widget(int item, int x, int y, Color text)
{
    struct range r;
    int v;

    if (!row_range(item, &r))
    {
        return;
    }

    v = slider(item * 8, (Rectangle){ (float)x, (float)y + 7, SLIDER_W, 8 }, *r.value, r.min, r.max, accent(), accent(), 1);

    if (v != *r.value)
    {
        selected = item;
        range_set(item, v);
    }

    d_text(TextFormat(r.format, *r.value), x + SLIDER_W + 18, y, FONT, text);

    if (round_button((Rectangle){ (float)x + SLIDER_W + 124, (float)y - 3, 28, 28 }, 0))
    {
        selected = item;
        range_set(item, *r.value - r.step);
    }

    if (round_button((Rectangle){ (float)x + SLIDER_W + 160, (float)y - 3, 28, 28 }, 1))
    {
        selected = item;
        range_set(item, *r.value + r.step);
    }
}

static void choice_widget(int item, int x, int y, Color text)
{
    Rectangle pill = { (float)x, (float)y - 3, CHOICE_W, 30 };
    Rectangle left = { (float)x, (float)y - 3, 40, 30 };
    Rectangle right = { (float)x + CHOICE_W - 40, (float)y - 3, 40, 30 };
    Rectangle mid = { (float)x + 40, (float)y - 3, CHOICE_W - 80, 30 };
    float hl = hot_anim(left, hovering(left));
    float hr = hot_anim(right, hovering(right));
    float hm = hot_anim(pill, hovering(pill));

    surface(pill, 15, Fade(WHITE, 0.05f + 0.04f * hm), Fade(WHITE, 0.14f + 0.12f * hm));

    if (!input_pass)
    {
        if (hl > 0.01f)
        {
            DrawRectangleRounded(left, roundness(left, 15), 10, Fade(WHITE, 0.10f * hl));
        }

        if (hr > 0.01f)
        {
            DrawRectangleRounded(right, roundness(right, 15), 10, Fade(WHITE, 0.10f * hr));
        }
    }

    chevron((int)left.x + 20, y + 12, -1, color_mix(GRAY, RAYWHITE, hl));
    chevron((int)right.x + 20, y + 12, 1, color_mix(GRAY, RAYWHITE, hr));
    d_text_center(choice_value(item), mid, FONT - 2, text);

    if (click(left))
    {
        selected = item;
        item_change(item, -1);
    }

    if (click(right) || click(mid))
    {
        selected = item;
        item_change(item, 1);
    }
}

static void switch_widget(int item, int x, int y, Color text)
{
    int on = switch_value(item);
    Rectangle pill = { (float)x, (float)y - 2, 56, 26 };
    Rectangle hit = { (float)x, (float)y - 4, 130, 30 };
    float *a = &switch_anim[item == DISPLAY_FULLSCREEN ? 0 : 1];

    if (!input_pass)
    {
        *a = approach(*a, on ? 1.0f : 0.0f, 16);
    }

    d_round(pill, 1.0f, color_mix(col_track, accent(), *a));

    if (!input_pass)
    {
        DrawCircle(x + 13 + (int)(30 * *a), y + 11, hovering(hit) ? 11.0f : 10.0f, RAYWHITE);
    }

    d_text(on ? "On" : "Off", x + 70, y, FONT, text);

    if (click(hit))
    {
        selected = item;
        item_change(item, 1);
    }
}

static int keycap(Rectangle r, const char *label)
{
    float h = hot_anim(r, hovering(r));
    int down = pressing(r);
    Rectangle face = { r.x, r.y + (down ? 3 : h * -1), r.width, r.height - 3 };

    if (!input_pass)
    {
        DrawRectangleRounded((Rectangle){ r.x, r.y + 3, r.width, r.height - 3 }, roundness(r, 7), 10, (Color){ 0, 0, 0, 120 });
        DrawRectangleRounded(face, roundness(face, 7), 10, color_mix((Color){ 44, 46, 58, 255 }, (Color){ 60, 64, 82, 255 }, h));
        DrawRectangleRoundedLinesEx(face, roundness(face, 7), 10, 1.0f, Fade(WHITE, 0.12f + 0.18f * h));
    }

    d_text_center(label, face, SMALL + 2, color_mix(LIGHTGRAY, RAYWHITE, h));

    return click(r);
}

static void key_widget(int item, int x, int y)
{
    int waiting = el_lib_async_atomic_get(&capturing) && item == selected;
    Rectangle b = { (float)x, (float)y - 3, 220, 30 };
    int was = locked;

    if (waiting)
    {
        float pulse = (float)((int)(GetTime() * 1000) % 1000) / 1000.0f;

        pulse = pulse < 0.5f ? pulse * 2 : (1 - pulse) * 2;
        surface(b, 8, Fade(accent(), 0.15f + 0.20f * pulse), Fade(accent(), 0.6f + 0.4f * pulse));
        d_text_center("Press a key...", b, SMALL + 2, RAYWHITE);
        locked = 0;

        if (button((Rectangle){ (float)x + 230, (float)y - 3, 100, 30 }, "Cancel", 1))
        {
            el_lib_async_atomic_set(&capturing, 0);
        }

        locked = was;
        return;
    }

    if (keycap(b, key_pretty(config->keys[key_slots[item]])))
    {
        capture_begin(item);
    }
}

static void color_widget(int item, int x, int y, Color text)
{
    struct el_game_skin_color c = *skin_color(item - SKIN_COLOR);

    d_rect((Rectangle){ (float)x - 1, (float)y - 3, 32, 30 }, GRAY);
    d_rect((Rectangle){ (float)x, (float)y - 2, 30, 28 }, color_of(c));

    for (int ch = 0; ch < 4; ch++)
    {
        int cx = x + 42 + ch * 112;
        int value = color_get(item, ch);
        int active = item == selected && ch == channel;
        struct el_game_skin_color lo = c;
        struct el_game_skin_color hi = c;
        unsigned char *l[4] = { &lo.r, &lo.g, &lo.b, &lo.a };
        unsigned char *h[4] = { &hi.r, &hi.g, &hi.b, &hi.a };
        int v;

        *l[ch] = 0;
        *h[ch] = 255;

        if (ch != 3)
        {
            lo.a = 255;
            hi.a = 255;
        }

        d_text(channel_names[ch], cx, y + 1, SMALL + 2, active ? YELLOW : GRAY);
        v = slider(item * 8 + 1 + ch, (Rectangle){ (float)cx + 18, (float)y + 7, 46, 8 }, value, 0, 255, color_of(lo), color_of(hi), 0);

        if (drag_id == item * 8 + 1 + ch)
        {
            selected = item;
            channel = ch;
        }

        if (v != value)
        {
            color_set(item, ch, v);
        }

        d_text(TextFormat("%d", value), cx + 72, y + 3, SMALL - 2, active ? YELLOW : text);
    }
}

static void action_widget(int item, int x, int y)
{
    const struct el_game_skin *skin = el_game_skin_get();
    Rectangle b = { LIST_X, (float)y - 3, 250, 30 };
    int was = locked;

    if (item == SKIN_SAVE_AS && typing)
    {
        Rectangle field = { (float)x, (float)y - 3, 250, 30 };
        int caret = (int)(GetTime() * 2) % 2;

        d_text("New skin name", LIST_X, y, FONT, RAYWHITE);
        d_round(field, 0.3f, col_track);
        d_text(TextFormat("%s%s", typed, caret ? "_" : ""), x + 10, y + 1, FONT - 2, RAYWHITE);
        locked = 0;

        if (button((Rectangle){ (float)x + 260, (float)y - 3, 60, 30 }, "OK", BUTTON_PRIMARY))
        {
            skin_commit();
        }

        if (button((Rectangle){ (float)x + 326, (float)y - 3, 90, 30 }, "Cancel", 1))
        {
            typing = 0;
        }

        locked = was;
        return;
    }

    if (button(b, item_label(item), item == SKIN_RELOAD ? BUTTON_DANGER : item == SKIN_SAVE ? BUTTON_PRIMARY : BUTTON_NORMAL))
    {
        selected = item;
        action(item);
    }

    if (item == SKIN_SAVE)
    {
        d_text(skin->name, x, y, FONT, LIGHTGRAY);
        d_text(skin_dirty ? "unsaved changes" : "saved", x + el_game_gui_text_width(skin->name, FONT) + 16, y + 3, SMALL,
               skin_dirty ? YELLOW : GRAY);
    }
}

static void hover_draw(int index, Rectangle r, int allowed)
{
    float *a;

    if (input_pass || index < 0 || index >= 64)
    {
        return;
    }

    a = &hover_anim[index];
    *a = approach(*a, allowed && hovering(r) ? 1.0f : 0.0f, 14);

    if (*a > 0.01f)
    {
        DrawRectangleRounded(r, 0.2f, 8, Fade(col_hover(), *a));
    }
}

static void file_widget(int item, int x, int y, Color text)
{
    const char *path = el_game_skin_get()->files[item - SKIN_FILE];

    d_text(path[0] ? text_fit_width(GetFileName(path), 170) : "None", x, y, FONT - 2, path[0] ? text : GRAY);

    if (button((Rectangle){ (float)x + 180, (float)y - 3, 110, 30 }, "Choose...", BUTTON_NORMAL))
    {
        selected = item;
        browse_target = item - SKIN_FILE;
        browse_open(BROWSE_FILE);
        return;
    }

    if (path[0] && button((Rectangle){ (float)x + 298, (float)y - 3, 80, 30 }, "Clear", BUTTON_DANGER))
    {
        selected = item;
        browse_target = item - SKIN_FILE;
        el_game_skin_take_file(browse_target, "");
        el_game_gui_skin_apply();
        skin_dirty = 1;
    }
}

static void row_pass(int item, int y)
{
    int x = tab == TAB_SKIN ? SKIN_VALUE_X : VALUE_X;
    int is_selected = item == selected;
    Color text = is_selected ? RAYWHITE : LIGHTGRAY;
    Color value = is_selected ? accent() : LIGHTGRAY;
    Rectangle row = { LIST_X - 20, (float)y - 6, tab == TAB_SKIN ? SKIN_BAR_W : BAR_W, ROW_H - 4 };
    int kind = row_kind(item);

    if (kind == KIND_HEADER)
    {
        d_text(item_label(item), LIST_X - 8, y + 6, SMALL, accent());
        d_rect((Rectangle){ (float)LIST_X - 8 + el_game_gui_text_width(item_label(item), SMALL) + 12, (float)y + 15,
                            (float)(row.width - el_game_gui_text_width(item_label(item), SMALL) - 30), 1 }, Fade(WHITE, 0.12f));
        return;
    }

    if (input_pass && hovering(row) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        selected = item;
    }

    hover_draw(item, row, !is_selected);

    if (kind == KIND_ACTION)
    {
        action_widget(item, x, y);
        return;
    }

    d_text(item_label(item), LIST_X, y, FONT, text);

    switch (kind)
    {
    case KIND_RANGE:
        range_widget(item, x, y, value);
        break;
    case KIND_CHOICE:
        choice_widget(item, x, y, value);
        break;
    case KIND_SWITCH:
        switch_widget(item, x, y, value);
        break;
    case KIND_KEY:
        key_widget(item, x, y);
        break;
    case KIND_FOLDER:
        d_text(path_fit(config->folders[item], FOLDER_TEXT_W), x, y, FONT, value);

        if (button((Rectangle){ (float)x + FOLDER_TEXT_W + 20, (float)y - 3, 100, 30 }, "Remove", 1))
        {
            folder_remove(item);
        }
        break;
    case KIND_ADD:
        if (button((Rectangle){ (float)x, (float)y - 3, 220, 30 }, "Browse...", 0))
        {
            selected = item;
            browse_open(tab == TAB_SKIN ? BROWSE_SKIN : BROWSE_MUSIC);
        }
        break;
    case KIND_COLOR:
        color_widget(item, x, y, value);
        break;
    case KIND_FILE:
        file_widget(item, x, y, value);
        break;
    }
}

static void folder_icon(int x, int y, Color c)
{
    d_rect((Rectangle){ (float)x, (float)y + 2, 10, 5 }, c);
    d_rect((Rectangle){ (float)x, (float)y + 5, 22, 15 }, c);
}

static void browse_row_pass(int row, int y)
{
    Rectangle bar = { LIST_X - 20, (float)y - 6, BAR_W, ROW_H - 4 };
    int is_selected = row == selected;
    Color text = is_selected ? RAYWHITE : LIGHTGRAY;

    hover_draw(row, bar, !is_selected && row);

    if (row == 0)
    {
        if (button((Rectangle){ LIST_X, (float)y - 3, 250, 30 },
                   browse_mode == BROWSE_FILE ? "No file" : browse_mode == BROWSE_SKIN ? "Load this skin" : "Add this folder",
                   browse_mode == BROWSE_FILE ? BUTTON_DANGER : BUTTON_PRIMARY))
        {
            browse_add();
            return;
        }

        if (browse_loading())
        {
            const char *dots[] = { "", ".", "..", "..." };

            d_text(TextFormat("Loading%s", dots[(int)(GetTime() * 4) % 4]), LIST_X + 270, y, FONT, accent());
            return;
        }

        d_text(path_fit(browse_path, 680), LIST_X + 270, y, FONT, accent());
        return;
    }

    if (row == 1)
    {
        d_text("..", LIST_X + 4, y, FONT, text);
        d_text("up one folder", LIST_X + 40, y + 3, SMALL + 2, GRAY);
    }
    else
    {
        if (browse_is_file[row - 2])
        {
            d_rect((Rectangle){ (float)LIST_X + 3, (float)y + 1, 16, 20 }, Fade(WHITE, 0.55f));
            d_rect((Rectangle){ (float)LIST_X + 5, (float)y + 3, 12, 16 }, (Color){ 30, 30, 40, 255 });
        }
        else
        {
            folder_icon(LIST_X, y, col_folder);
        }

        d_text(browse_names[row - 2], LIST_X + 36, y, FONT, browse_is_file[row - 2] ? accent() : text);

        if (browse_mode == BROWSE_SKIN && browse_is_skin[row - 2])
        {
            char path[1400];

            d_text("skin", LIST_X + 48 + el_game_gui_text_width(browse_names[row - 2], FONT), y + 3, SMALL, accent());

            if (button((Rectangle){ LIST_X + BAR_W - 130, (float)y - 3, 100, 30 }, "Load", BUTTON_PRIMARY))
            {
                snprintf(path, sizeof(path), "%s/%s", strcmp(browse_path, "/") ? browse_path : "", browse_names[row - 2]);
                skin_import(path);
                return;
            }
        }
    }

    if (click(bar))
    {
        selected = row;
        browse_enter(row);
    }
}

static void tabs_pass(void)
{
    int x = LIST_X;

    for (int i = 0; i < TAB_COUNT; i++)
    {
        int w = el_game_gui_text_width(tab_names[i], 22);
        Rectangle r = { (float)x - 14, TAB_Y - 8, (float)w + 28, 38 };
        int hot = hovering(r);

        if (i == tab && !input_pass)
        {
            if (tab_w_anim <= 0)
            {
                tab_x_anim = (float)x;
                tab_w_anim = (float)w;
            }

            tab_x_anim = approach(tab_x_anim, (float)x, 18);
            tab_w_anim = approach(tab_w_anim, (float)w, 18);
        }

        d_text(tab_names[i], x, TAB_Y, 22, i == tab ? RAYWHITE : hot ? LIGHTGRAY : GRAY);

        if (click(r) && i != tab)
        {
            tab = i;
            selected = 0;
            scroll = 0;
        }

        x += w + 44;
    }

    d_rect((Rectangle){ LIST_X - 14, TAB_Y + 34, (float)(x - LIST_X - 30), 1 }, (Color){ 255, 255, 255, 30 });
    d_round((Rectangle){ tab_x_anim, TAB_Y + 32, tab_w_anim, 4 }, 1.0f, accent());
}

static void list_pass(void)
{
    int count = rows_count();
    int wide = tab == TAB_SKIN && !browsing ? SKIN_BAR_W : BAR_W;
    Rectangle area = { LIST_X - 40, LIST_Y - 6, (float)wide + 20, VISIBLE_ROWS * ROW_H };
    int first;

    if (input_pass)
    {
        float wheel = GetMouseWheelMove();

        if (wheel != 0 && hovering(area))
        {
            scroll -= wheel > 0 ? 2 : -2;
        }

        if (follow)
        {
            scroll = selected < scroll ? selected : selected >= scroll + VISIBLE_ROWS ? selected - VISIBLE_ROWS + 1 : scroll;
            follow = 0;
        }

        scroll = clamp_int(scroll, 0, count > VISIBLE_ROWS ? count - VISIBLE_ROWS : 0);
    }

    clip_on = 1;
    clip_rect = area;

    if (!input_pass)
    {
        el_game_gui_clip(area);
        DrawRectangleRounded((Rectangle){ LIST_X - 20, LIST_Y - 6 + (sel_anim - scroll_anim) * ROW_H, (float)wide, ROW_H - 4 }, 0.2f, 8, col_select());
    }

    first = (int)scroll_anim;

    for (int i = first; i < rows_count() && i <= first + VISIBLE_ROWS; i++)
    {
        int y = LIST_Y + (int)((i - scroll_anim) * ROW_H + 0.5f);

        if (browsing)
        {
            browse_row_pass(i, y);
        }
        else
        {
            row_pass(i, y);
        }
    }

    if (!input_pass)
    {
        el_game_gui_unclip();
    }

    clip_on = 0;
    count = rows_count();

    if (!input_pass && count > VISIBLE_ROWS)
    {
        int track = VISIBLE_ROWS * ROW_H;
        int knob = track * VISIBLE_ROWS / count;
        int top = LIST_Y - 6 + (int)((track - knob) * scroll_anim / (count - VISIBLE_ROWS));

        DrawRectangleRounded((Rectangle){ LIST_X - 36, LIST_Y - 6, 6, (float)track }, 1.0f, 4, col_track);
        DrawRectangleRounded((Rectangle){ LIST_X - 36, (float)top, 6, (float)knob }, 1.0f, 4, GRAY);
    }
}

static void anim_update(void)
{
    int key = tab * 2 + browsing;

    if (key != anim_key || anim_snap)
    {
        anim_key = key;
        anim_snap = 0;
        sel_anim = (float)selected;
        scroll_anim = (float)scroll;
        memset(hover_anim, 0, sizeof(hover_anim));
        return;
    }

    sel_anim = approach(sel_anim, (float)selected, 22);
    scroll_anim = approach(scroll_anim, (float)scroll, 16);
}

static int preview_lane_x(const struct el_game_skin *skin, int lane)
{
    if (skin->scratch_right)
    {
        return el_game_skin_lane_offset(skin, lane);
    }

    return el_game_skin_lane_offset(skin, lane);
}

static void preview_draw(void)
{
    const struct el_game_skin *skin = el_game_skin_get();
    int total = skin_lanes_width(skin);
    float k = (float)PREVIEW_W / SCREEN_W;
    int map_h = (int)(SCREEN_H * k);
    float z = (float)ZOOM_H / SCREEN_H;
    int ox = PREVIEW_X + (PREVIEW_W - (int)(total * z)) / 2;
    int lanes = PREVIEW_X + (int)(skin->lanes_x * k);

    el_game_gui_text("Preview", PREVIEW_X, MAP_Y - 24, SMALL, GRAY);
    DrawRectangle(PREVIEW_X, MAP_Y, PREVIEW_W, map_h, color_of(skin->background));
    DrawRectangle(lanes, MAP_Y, (int)(total * k), map_h, color_of(skin->lane));
    DrawRectangleLines(lanes, MAP_Y, (int)(total * k), map_h, LIGHTGRAY);
    DrawRectangle(lanes, MAP_Y + (int)(skin->judge_y * k), (int)(total * k), 2, color_of(skin->judge_line));
    DrawRectangleLines(PREVIEW_X, MAP_Y, PREVIEW_W, map_h, GRAY);

    DrawRectangle(PREVIEW_X, ZOOM_Y, PREVIEW_W, ZOOM_H, color_of(skin->background));

    for (int i = 0; i < EL_GAME_SKIN_LANES; i++)
    {
        int x = ox + (int)(preview_lane_x(skin, i) * z);
        int w = (int)(el_game_skin_lane_width(skin, i) * z);
        int h = skin->note_height * z < 2 ? 2 : (int)(skin->note_height * z);
        int y = ZOOM_Y + (int)(skin->judge_y * z) - h - 18 - ((i * 37) % 5) * 24;

        DrawRectangle(x, ZOOM_Y, w, ZOOM_H, color_of(skin->lane));
        DrawRectangleLines(x, ZOOM_Y, w, ZOOM_H, color_of(skin->lane_line));
        DrawRectangle(x + 1, y, w - 2, h, color_of(skin->notes[i]));
    }

    DrawRectangle(ox, ZOOM_Y + (int)(skin->judge_y * z), (int)(total * z), 3, color_of(skin->judge_line));
    DrawRectangleLines(PREVIEW_X, ZOOM_Y, PREVIEW_W, ZOOM_H, GRAY);
}

static void screen_pass(void)
{
    int capture = el_lib_async_atomic_get(&capturing);
    const char *back = browsing || typing || capture ? "Cancel" : "Back";

    if (!browsing && is_header(selected))
    {
        selected = (selected + 1) % item_count();
        follow = 1;
    }

    d_round((Rectangle){ LIST_X - 64, 20, SCREEN_W - LIST_X + 44, SCREEN_H - 32 }, 0.04f, color_of(el_game_skin_get()->panel));
    d_text(!browsing ? "Settings" : browse_mode == BROWSE_FILE ? (el_game_skin_file_is_sound(browse_target) ? "Choose a sound" : browse_target == EL_GAME_SKIN_FILE_FONT ? "Choose a font" : "Choose an image") : browse_mode == BROWSE_SKIN ? "Choose a skin folder" : "Choose a music folder", LIST_X, 40, 40, RAYWHITE);

    locked = capture || typing || browsing;
    tabs_pass();

    locked = capture || typing || (browsing && browse_loading());
    list_pass();

    locked = 0;

    if (!input_pass)
    {
        if (tab == TAB_SKIN && !browsing)
        {
            preview_draw();
        }

        el_game_gui_text(row_desc(), LIST_X, DESC_Y, SMALL + 2, LIGHTGRAY);

        if (message[0] && GetTime() - message_time < MESSAGE_SEC)
        {
            float left = (float)(MESSAGE_SEC - (GetTime() - message_time));
            float fade = left < 0.6f ? left / 0.6f : 1.0f;

            el_game_gui_text(message, LIST_X, MESSAGE_Y, 20, Fade(message_ok ? accent() : RED, fade));
        }

        el_game_gui_text(help_text(), LIST_X, HELP_Y, SMALL, GRAY);
    }

    if (button((Rectangle){ 1100, 672, 140, 36 }, back, 0))
    {
        back_clicked = 1;
    }

    if (!input_pass)
    {
        float t = (float)((GetTime() - open_time) / 0.2);

        if (t < 1)
        {
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, (1 - t) * (1 - t) * 0.85f));
        }
    }
}

void el_game_settings_open(struct el_game_config *c)
{
    config = c;
    tab = TAB_GAMEPLAY;
    selected = 0;
    scroll = 0;
    follow = 0;
    channel = 0;
    skin_dirty = 0;
    typing = 0;
    browsing = 0;
    drag_id = -1;
    message[0] = '\0';
    open_time = GetTime();
    anim_key = -1;
    tab_w_anim = 0;
    switch_anim[0] = (float)c->fullscreen;
    switch_anim[1] = (float)c->show_fps;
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
    browse_poll();

    int busy = el_lib_async_atomic_get(&capturing) || typing || browsing;
    int state;

    back_clicked = 0;

    if (el_lib_async_atomic_get(&capturing))
    {
        capture_finish();
    }
    else if (typing)
    {
        typing_update();
    }
    else if (browsing)
    {
        browse_update();
    }
    else
    {
        menu_update();
    }

    mouse = el_game_gui_mouse();
    mouse_hot = 0;
    consumed = 0;

    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        drag_id = -1;
    }

    input_pass = 1;
    screen_pass();
    input_pass = 0;
    anim_update();

    state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    screen_pass();
    el_game_gui_end();

    if (mouse_hot != cursor_hand)
    {
        SetMouseCursor(mouse_hot ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
        cursor_hand = mouse_hot;
    }

    if (state != EL_GAME_GUI_BACK && !back_clicked)
    {
        return EL_GAME_GUI_CONTINUE;
    }

    if (el_lib_async_atomic_get(&capturing))
    {
        el_lib_async_atomic_set(&capturing, 0);
        return EL_GAME_GUI_CONTINUE;
    }

    if (typing)
    {
        typing = 0;
        return EL_GAME_GUI_CONTINUE;
    }

    if (browsing)
    {
        browse_close();
        return EL_GAME_GUI_CONTINUE;
    }

    if (busy)
    {
        return EL_GAME_GUI_CONTINUE;
    }

    browse_wait();
    skin_save();
    el_game_config_save(config);
    el_game_config_apply(config);
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    cursor_hand = 0;

    return EL_GAME_GUI_BACK;
}
