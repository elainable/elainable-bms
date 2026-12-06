// made by Claude

#include "el_game_select.h"
#include "el_bms.h"
#include "el_game_gui.h"
#include "el_game_judge.h"
#include "el_game_skin.h"
#include "el_lib_vec.h"
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define WIDTH 1280
#define HEIGHT 720
#define CARD_X 32
#define CARD_Y 28
#define CARD_W 520
#define CARD_H 664
#define PAD 24
#define PANEL_X 576
#define PANEL_W 672
#define LIST_X 592
#define LIST_W 640
#define LIST_Y 92
#define ROW_H 46
#define ROWS 12
#define WHEEL_ROWS 3
#define PAGE_ROWS 10
#define GAUGE_Y 368

static el_bms_headers songs;
static size_t selected;
static el_bms_headers finished;
static const char (*folders)[512];
static int folder_count;
static int folder_next_index;
static long scroll;
static float scroll_anim;
static float sel_anim;
static int follow;
static double open_time;
static float row_hover[64];
static Vector2 mouse;
static int clicked;

static int song_cmp(const void *a, const void *b)
{
    const struct el_bms_header *x = a;
    const struct el_bms_header *y = b;
    int c = strcasecmp(x->title, y->title);

    return c ? c : x->level - y->level;
}

static void folder_next(void)
{
    while (folder_next_index < folder_count && el_bms_library_done())
    {
        struct el_bms_header h;

        for (size_t i = 0; !el_bms_library_get(i, &h); i++)
        {
            el_lib_vec_push(&finished, h);
        }

        el_bms_library_free();
        el_bms_library_start(folders[folder_next_index++]);
    }
}

static int scan_done(void)
{
    return folder_count == 0 || (folder_next_index >= folder_count && el_bms_library_done());
}

static void songs_sync(void)
{
    size_t count;
    char path[sizeof(songs.ptr->path)] = "";

    folder_next();
    count = el_bms_library_count();

    if (finished.len + count == songs.len)
    {
        return;
    }

    if (songs.len)
    {
        snprintf(path, sizeof(path), "%s", songs.ptr[selected].path);
    }

    el_lib_vec_clear(&songs);

    for (size_t i = 0; i < finished.len; i++)
    {
        el_lib_vec_push(&songs, finished.ptr[i]);
    }

    for (size_t i = 0; i < count; i++)
    {
        struct el_bms_header h;

        if (!el_bms_library_get(i, &h))
        {
            el_lib_vec_push(&songs, h);
        }
    }

    qsort(songs.ptr, songs.len, sizeof(*songs.ptr), song_cmp);
    selected = 0;

    for (size_t i = 0; i < songs.len; i++)
    {
        if (!strcmp(songs.ptr[i].path, path))
        {
            selected = i;
        }
    }
}

static const char *difficulty_name(int difficulty)
{
    switch (difficulty)
    {
    case 1: return "Beginner";
    case 2: return "Normal";
    case 3: return "Hyper";
    case 4: return "Another";
    case 5: return "Insane";
    }

    return "";
}

static Color difficulty_color(int difficulty)
{
    switch (difficulty)
    {
    case 1: return (Color){ 110, 220, 120, 255 };
    case 2: return (Color){ 102, 191, 255, 255 };
    case 3: return (Color){ 250, 200, 60, 255 };
    case 4: return (Color){ 240, 80, 90, 255 };
    case 5: return (Color){ 200, 110, 255, 255 };
    }

    return GRAY;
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

static Color accent(void)
{
    struct el_game_skin_color c = el_game_skin_get()->accent;

    return (Color){ c.r, c.g, c.b, 255 };
}

static Color accent_dim(float k, unsigned char alpha)
{
    Color a = accent();

    return (Color){ (unsigned char)(12 + a.r * k), (unsigned char)(12 + a.g * k), (unsigned char)(18 + a.b * k), alpha };
}

static float roundness(Rectangle r, float radius)
{
    float side = r.width < r.height ? r.width : r.height;

    return side > 0 ? radius * 2 / side : 0;
}

static void surface(Rectangle r, float radius, Color fill, Color edge)
{
    DrawRectangleRounded(r, roundness(r, radius), 10, fill);
    DrawRectangleRoundedLinesEx(r, roundness(r, radius), 10, 1.0f, edge);
}

static int hovering(Rectangle r)
{
    return CheckCollisionPointRec(mouse, r);
}

static int click(Rectangle r)
{
    if (clicked || !hovering(r) || !IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        return 0;
    }

    clicked = 1;

    return 1;
}

static float hot_anim(Rectangle r, int hot)
{
    static struct {
        int     key;
        float   t;
    } cache[32];
    int key = (int)r.x * 7919 + (int)r.y * 31 + (int)r.width + 1;
    int i = (int)((unsigned)key % 32);

    if (cache[i].key != key)
    {
        cache[i].key = key;
        cache[i].t = 0;
    }

    cache[i].t = approach(cache[i].t, hot ? 1.0f : 0.0f, 16);

    return cache[i].t;
}

static void text_center(const char *text, Rectangle r, int size, Color c)
{
    el_game_gui_text(text, (int)(r.x + (r.width - el_game_gui_text_width(text, size)) / 2), (int)(r.y + (r.height - size) / 2), size, c);
}

static const char *text_fit(const char *text, int size, int width)
{
    static char out[512];
    size_t len;

    if (el_game_gui_text_width(text, size) <= width)
    {
        return text;
    }

    snprintf(out, sizeof(out), "%s", text);
    len = strlen(out);

    while (len > 0 && el_game_gui_text_width(TextFormat("%s...", out), size) > width)
    {
        out[--len] = '\0';
    }

    return TextFormat("%s...", out);
}

static int button(Rectangle r, const char *label, int size, int primary)
{
    float h = hot_anim(r, hovering(r));
    Rectangle face = r;

    if (hovering(r) && IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        face.y += 1;
    }

    if (primary)
    {
        surface(face, 10, color_mix(accent_dim(0.55f, 255), accent_dim(0.8f, 255), h), Fade(WHITE, 0.12f + 0.15f * h));
        text_center(label, face, size, RAYWHITE);
    }
    else
    {
        surface(face, 10, Fade(WHITE, 0.05f + 0.09f * h), Fade(WHITE, 0.14f + 0.18f * h));
        text_center(label, face, size, color_mix(LIGHTGRAY, RAYWHITE, h));
    }

    return click(r);
}

static void chevron(int cx, int cy, int dir, Color c)
{
    DrawLineEx((Vector2){ (float)cx - 4 * dir, (float)cy - 7 }, (Vector2){ (float)cx + 4 * dir, (float)cy }, 2.0f, c);
    DrawLineEx((Vector2){ (float)cx + 4 * dir, (float)cy }, (Vector2){ (float)cx - 4 * dir, (float)cy + 7 }, 2.0f, c);
}

static int chip(int x, int y, const char *text, Color c)
{
    int w = el_game_gui_text_width(text, 18) + 28;
    Rectangle r = { (float)x, (float)y, (float)w, 32 };

    surface(r, 16, Fade(c, 0.16f), Fade(c, 0.55f));
    text_center(text, r, 18, color_mix(c, RAYWHITE, 0.35f));

    return w;
}

static void gauge_change(int dir)
{
    el_game_judge_gauge_type((el_game_judge_gauge() + dir + EL_GAME_GAUGE_COUNT) % EL_GAME_GAUGE_COUNT);
}

static void gauge_draw(void)
{
    static const char *names[EL_GAME_GAUGE_COUNT] = { "Assist Easy", "Easy", "Normal", "Hard", "Ex-Hard", "Hazard" };
    static const char *info[EL_GAME_GAUGE_COUNT] = {
        "Starts at 20%. Clear with 60% at the end. Misses hurt less.",
        "Starts at 20%. Clear with 80% at the end. Misses hurt less.",
        "Starts at 20%. Clear with 80% at the end.",
        "Starts full. The song ends if it runs out.",
        "Like Hard, but misses hurt twice as much.",
        "One BAD or POOR ends the song.",
    };
    int type = el_game_judge_gauge();
    unsigned char rgb[3];
    Color c;
    Rectangle pill = { CARD_X + PAD, GAUGE_Y, CARD_W - PAD * 2, 44 };
    Rectangle left = { pill.x, pill.y, 52, pill.height };
    Rectangle right = { pill.x + pill.width - 52, pill.y, 52, pill.height };
    Rectangle mid = { pill.x + 52, pill.y, pill.width - 104, pill.height };
    float hl;
    float hr;

    el_game_judge_gauge_color(type, 1, rgb);
    c = (Color){ rgb[0], rgb[1], rgb[2], 255 };
    hl = hot_anim(left, hovering(left));
    hr = hot_anim(right, hovering(right));

    el_game_gui_text("Gauge", CARD_X + PAD, GAUGE_Y - 28, 18, GRAY);
    surface(pill, 22, Fade(c, 0.10f), Fade(c, 0.45f));

    if (hl > 0.01f)
    {
        DrawRectangleRounded(left, roundness(left, 22), 10, Fade(WHITE, 0.10f * hl));
    }

    if (hr > 0.01f)
    {
        DrawRectangleRounded(right, roundness(right, 22), 10, Fade(WHITE, 0.10f * hr));
    }

    chevron((int)left.x + 26, (int)pill.y + 22, -1, color_mix(GRAY, RAYWHITE, hl));
    chevron((int)right.x + 26, (int)pill.y + 22, 1, color_mix(GRAY, RAYWHITE, hr));
    text_center(names[type], mid, 24, c);
    el_game_gui_text(info[type], CARD_X + PAD, GAUGE_Y + 56, 16, LIGHTGRAY);

    if (click(left))
    {
        gauge_change(-1);
    }

    if (click(right) || click(mid))
    {
        gauge_change(1);
    }
}

static int card_draw(void)
{
    const struct el_bms_header *h = &songs.ptr[selected];
    Color c = difficulty_color(h->difficulty);
    int width = CARD_W - PAD * 2;
    int size = 32;
    int x = CARD_X + PAD;
    int play;

    while (size > 20 && el_game_gui_text_width(h->title, size) > width)
    {
        size -= 2;
    }

    DrawRectangleRounded((Rectangle){ CARD_X + PAD, 140, 48, 4 }, 1.0f, 4, c);
    el_game_gui_text(text_fit(h->title, size, width), x, 158, size, RAYWHITE);
    el_game_gui_text(text_fit(h->artist, 20, width), x, 204, 20, LIGHTGRAY);
    el_game_gui_text(text_fit(h->genre, 16, width), x, 232, 16, GRAY);

    x += chip(x, 272, TextFormat("BPM %.0f", h->bpm), LIGHTGRAY) + 10;
    x += chip(x, 272, TextFormat("Level %d", h->level), c) + 10;

    if (difficulty_name(h->difficulty)[0])
    {
        chip(x, 272, difficulty_name(h->difficulty), c);
    }

    DrawRectangle(CARD_X + PAD, 324, width, 1, Fade(WHITE, 0.10f));
    gauge_draw();

    play = button((Rectangle){ CARD_X + PAD, CARD_Y + CARD_H - PAD - 54, 300, 54 }, "Play", 24, 1);

    if (button((Rectangle){ CARD_X + PAD + 312, CARD_Y + CARD_H - PAD - 54, width - 312, 54 }, "Settings", 20, 0))
    {
        return EL_GAME_SELECT_SETTINGS;
    }

    return play ? EL_GAME_SELECT_PLAY : 0;
}

static int empty_draw(void)
{
    Rectangle r = { CARD_X + PAD, 300, CARD_W - PAD * 2, 54 };

    if (!scan_done())
    {
        el_game_gui_text("Looking for charts...", CARD_X + PAD, 170, 24, LIGHTGRAY);
        return 0;
    }

    el_game_gui_text("No charts found", CARD_X + PAD, 170, 28, RAYWHITE);
    el_game_gui_text("Add a folder with BMS charts in", CARD_X + PAD, 214, 18, LIGHTGRAY);
    el_game_gui_text("Settings > Music folders.", CARD_X + PAD, 238, 18, LIGHTGRAY);

    return button(r, "Open settings", 22, 1) ? EL_GAME_SELECT_SETTINGS : 0;
}

static void list_scroll(void)
{
    long max = songs.len > ROWS ? (long)songs.len - ROWS : 0;

    if (follow)
    {
        if ((long)selected < scroll + 1)
        {
            scroll = (long)selected - 1;
        }

        if ((long)selected > scroll + ROWS - 2)
        {
            scroll = (long)selected - ROWS + 2;
        }

        follow = 0;
    }

    scroll = scroll < 0 ? 0 : scroll > max ? max : scroll;
}

static int list_draw(void)
{
    Rectangle area = { LIST_X, LIST_Y, LIST_W, ROWS * ROW_H };
    int play = 0;
    long first;

    el_game_gui_text("Songs", LIST_X + 8, 44, 24, RAYWHITE);
    el_game_gui_text(scan_done() ? TextFormat("%zu", songs.len) : TextFormat("%zu  scanning...", songs.len),
                     LIST_X + 20 + el_game_gui_text_width("Songs", 24), 50, 16, GRAY);

    if (!songs.len)
    {
        return 0;
    }

    el_game_gui_clip(area);
    DrawRectangleRounded((Rectangle){ LIST_X, LIST_Y + (sel_anim - scroll_anim) * ROW_H + 3, LIST_W - 14, ROW_H - 6 },
                         0.3f, 8, accent_dim(0.32f, 230));

    first = (long)scroll_anim;

    for (long i = first; i < (long)songs.len && i <= first + ROWS; i++)
    {
        const struct el_bms_header *h = &songs.ptr[i];
        Color c = difficulty_color(h->difficulty);
        float y = LIST_Y + (i - scroll_anim) * ROW_H;
        Rectangle row = { LIST_X, y + 3, LIST_W - 14, ROW_H - 6 };
        Rectangle badge = { LIST_X + 10, y + 9, 44, 28 };
        float *hv = &row_hover[i % 64];
        int is_selected = (size_t)i == selected;
        int hot = hovering(row) && hovering(area);
        const char *diff = difficulty_name(h->difficulty);
        int diff_w = diff[0] ? el_game_gui_text_width(diff, 14) : 0;

        *hv = approach(*hv, hot && !is_selected ? 1.0f : 0.0f, 16);

        if (*hv > 0.01f)
        {
            DrawRectangleRounded(row, 0.3f, 8, Fade(WHITE, 0.06f * *hv));
        }

        surface(badge, 8, Fade(c, is_selected ? 0.30f : 0.16f), Fade(c, 0.7f));
        text_center(TextFormat("%d", h->level), badge, 18, color_mix(c, RAYWHITE, 0.3f));
        el_game_gui_text(text_fit(h->title, 20, LIST_W - 110 - diff_w), LIST_X + 70, (int)y + 13, 20,
                         is_selected ? RAYWHITE : color_mix(LIGHTGRAY, RAYWHITE, *hv));

        if (diff[0])
        {
            el_game_gui_text(diff, LIST_X + LIST_W - 30 - diff_w, (int)y + 17, 14, Fade(c, is_selected ? 1.0f : 0.7f));
        }

        if (hot && click(row))
        {
            if (is_selected)
            {
                play = 1;
            }
            else
            {
                selected = (size_t)i;
            }
        }
    }

    el_game_gui_unclip();

    if (songs.len > ROWS)
    {
        float track = ROWS * ROW_H - 8;
        float knob = track * ROWS / (float)songs.len;
        float top = LIST_Y + 4 + (track - knob) * scroll_anim / (float)(songs.len - ROWS);

        DrawRectangleRounded((Rectangle){ LIST_X + LIST_W - 6, LIST_Y + 4, 4, track }, 1.0f, 4, Fade(WHITE, 0.06f));
        DrawRectangleRounded((Rectangle){ LIST_X + LIST_W - 6, top, 4, knob }, 1.0f, 4, Fade(WHITE, 0.35f));
    }

    return play;
}

static int screen_draw(void)
{
    int action = 0;
    float t = (float)((GetTime() - open_time) / 0.25);

    struct el_game_skin_color p = el_game_skin_get()->panel;
    Color panel = { p.r, p.g, p.b, p.a };

    surface((Rectangle){ CARD_X, CARD_Y, CARD_W, CARD_H }, 18, panel, Fade(WHITE, 0.08f));
    surface((Rectangle){ PANEL_X, CARD_Y, PANEL_W, CARD_H }, 18, panel, Fade(WHITE, 0.08f));

    el_game_gui_text("Select music", CARD_X + PAD, 48, 34, RAYWHITE);

    action = songs.len ? card_draw() : empty_draw();

    if (list_draw())
    {
        action = EL_GAME_SELECT_PLAY;
    }

    el_game_gui_text("Up/Down select   Left/Right gauge   Enter play   F1 settings   Esc quit   F11 fullscreen",
                     LIST_X + 8, CARD_Y + CARD_H - 34, 14, GRAY);

    if (t < 1)
    {
        DrawRectangle(0, 0, WIDTH, HEIGHT, Fade(BLACK, (1 - t) * (1 - t) * 0.85f));
    }

    return action;
}

void el_game_select_init(const char (*list)[512], int count)
{
    folders = list;
    folder_count = count;
    folder_next_index = 0;
    selected = 0;
    scroll = 0;
    scroll_anim = 0;
    sel_anim = 0;
    open_time = GetTime();
    el_lib_vec_clear(&finished);
    el_lib_vec_clear(&songs);

    if (folder_count > 0)
    {
        el_bms_library_start(folders[folder_next_index++]);
    }
}

void el_game_select_free(void)
{
    el_bms_library_free();
    el_lib_vec_free(&songs);
    el_lib_vec_free(&finished);
}

int el_game_select_frame(char *out, size_t size)
{
    int action;
    int state;
    float wheel;

    songs_sync();
    mouse = el_game_gui_mouse();
    clicked = 0;

    if (songs.len && (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)))
    {
        selected = (selected + 1) % songs.len;
        follow = 1;
    }

    if (songs.len && (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)))
    {
        selected = (selected + songs.len - 1) % songs.len;
        follow = 1;
    }

    if (songs.len && (IsKeyPressed(KEY_PAGE_DOWN) || IsKeyPressedRepeat(KEY_PAGE_DOWN)))
    {
        selected = selected + PAGE_ROWS < songs.len ? selected + PAGE_ROWS : songs.len - 1;
        follow = 1;
    }

    if (songs.len && (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressedRepeat(KEY_PAGE_UP)))
    {
        selected = selected > PAGE_ROWS ? selected - PAGE_ROWS : 0;
        follow = 1;
    }

    if (songs.len && IsKeyPressed(KEY_HOME))
    {
        selected = 0;
        follow = 1;
    }

    if (songs.len && IsKeyPressed(KEY_END))
    {
        selected = songs.len - 1;
        follow = 1;
    }

    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT))
    {
        gauge_change(1);
    }

    if (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT))
    {
        gauge_change(-1);
    }

    wheel = GetMouseWheelMove();

    if (wheel != 0 && CheckCollisionPointRec(mouse, (Rectangle){ PANEL_X, CARD_Y, PANEL_W, CARD_H }))
    {
        scroll -= wheel > 0 ? WHEEL_ROWS : -WHEEL_ROWS;
    }

    list_scroll();
    scroll_anim = approach(scroll_anim, (float)scroll, 16);
    sel_anim = approach(sel_anim, (float)selected, 22);

    int enter = songs.len && IsKeyPressed(KEY_ENTER);
    int settings = IsKeyPressed(KEY_F1);

    state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    action = screen_draw();
    el_game_gui_end();

    if (settings || action == EL_GAME_SELECT_SETTINGS)
    {
        return EL_GAME_SELECT_SETTINGS;
    }

    if (songs.len && (enter || action == EL_GAME_SELECT_PLAY))
    {
        snprintf(out, size, "%s", songs.ptr[selected].path);
        return EL_GAME_SELECT_PLAY;
    }

    return state;
}
