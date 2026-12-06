// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_gui.h"
#include "el_debug.h"
#include "el_lib_async.h"
#include "el_bms.h"
#include "el_game_config.h"
#include "el_game_judge.h"
#include "el_game_skin.h"
#include <raylib.h>
#include <stdio.h>

#define WIDTH 1280
#define HEIGHT 720
#define SCROLL_SPEED 800
#define GAUGE_H 18
#define GAUGE_SEGMENTS 50
#define INFO_GAP 110
#define FONT_SIZE 96

static el_lib_async_atomic lane_down[EL_GAME_GUI_LANES];
static int scroll_speed = SCROLL_SPEED;
static int show_fps;
static int display_fps = EL_GAME_FPS_MONITOR;
static int display_sharp;

static void display_apply(void);
static const struct el_bms *chart;
static int chart_rate;
static size_t chart_first;

static Font font;
static int font_loaded;
static Texture2D textures[EL_GAME_SKIN_FILES];

static Color color_of(struct el_game_skin_color c)
{
    return (Color){ c.r, c.g, c.b, c.a };
}

void el_game_gui_text(const char *text, int x, int y, int size, Color color)
{
    if (font_loaded)
    {
        DrawTextEx(font, text, (Vector2){ (float)x, (float)y }, (float)size, 1.0f, color);
        return;
    }

    DrawText(text, x, y, size, color);
}

int el_game_gui_text_width(const char *text, int size)
{
    if (font_loaded)
    {
        return (int)MeasureTextEx(font, text, (float)size, 1.0f).x;
    }

    return MeasureText(text, size);
}

static int lane_width(int lane)
{
    const struct el_game_skin *skin = el_game_skin_get();

    return lane ? skin->key_width : skin->scratch_width;
}

static Color lane_color(int lane)
{
    return color_of(el_game_skin_get()->notes[lane]);
}

static int lanes_left(void)
{
    return el_game_skin_get()->lanes_x;
}

static int lanes_right(void)
{
    const struct el_game_skin *skin = el_game_skin_get();

    return skin->lanes_x + el_game_skin_lanes_width(skin);
}

static int lane_x(int lane)
{
    const struct el_game_skin *skin = el_game_skin_get();
    int step = skin->key_width + skin->lane_gap;

    if (skin->scratch_right)
    {
        return lane ? skin->lanes_x + (lane - 1) * step : lanes_right() - skin->scratch_width;
    }

    return lane ? skin->lanes_x + skin->scratch_width + skin->lane_gap + (lane - 1) * step : skin->lanes_x;
}

static int info_x(void)
{
    return (lanes_left() + lanes_right()) / 2 < WIDTH / 2 ? lanes_right() + INFO_GAP : 40;
}

static int texture_ready(int file)
{
    return textures[file].id != 0;
}

static void texture_draw(int file, Rectangle dst, Color tint)
{
    Texture2D t = textures[file];

    DrawTexturePro(t, (Rectangle){ 0, 0, (float)t.width, (float)t.height }, dst, (Vector2){ 0, 0 }, 0, tint);
}

Color el_game_gui_judge_color(int judge)
{
    const struct el_game_skin *skin = el_game_skin_get();

    if (judge < EL_JUDGE_PGREAT || judge > EL_JUDGE_POOR)
    {
        return GRAY;
    }

    return color_of(skin->judges[judge - EL_JUDGE_PGREAT]);
}

static void lanes_draw(void)
{
    const struct el_game_skin *skin = el_game_skin_get();
    int judge_y = skin->judge_y;
    int beam = skin->beam_height;
    float alpha = skin->beam_alpha / 255.0f;
    int width = lanes_right() - lanes_left();

    if (texture_ready(EL_GAME_SKIN_FILE_LANE))
    {
        texture_draw(EL_GAME_SKIN_FILE_LANE, (Rectangle){ (float)lanes_left(), 0, (float)width, HEIGHT }, WHITE);
    }

    for (int i = 0; i < EL_GAME_GUI_LANES; i++)
    {
        int x = lane_x(i);
        int w = lane_width(i);
        Color c = lane_color(i);

        DrawRectangle(x, 0, w, HEIGHT, color_of(skin->lane));
        DrawRectangleLines(x, 0, w, HEIGHT, color_of(skin->lane_line));

        if (el_lib_async_atomic_get(&lane_down[i]))
        {
            if (texture_ready(EL_GAME_SKIN_FILE_BEAM))
            {
                texture_draw(EL_GAME_SKIN_FILE_BEAM, (Rectangle){ (float)x, (float)(judge_y - beam), (float)w, (float)beam }, Fade(c, alpha));
            }
            else
            {
                DrawRectangleGradientV(x, judge_y - beam, w, beam, Fade(c, 0.0f), Fade(c, alpha));
            }

            DrawRectangle(x, judge_y + 8, w, 40, c);
        }
        else
        {
            DrawRectangle(x, judge_y + 8, w, 40, Fade(c, 0.25f));
        }
    }

    if (texture_ready(EL_GAME_SKIN_FILE_JUDGE_LINE))
    {
        Texture2D t = textures[EL_GAME_SKIN_FILE_JUDGE_LINE];
        float h = t.width ? (float)t.height * width / t.width : 6;

        h = h > 64 ? 64 : h < 2 ? 2 : h;
        texture_draw(EL_GAME_SKIN_FILE_JUDGE_LINE, (Rectangle){ (float)lanes_left(), judge_y + 3 - h / 2, (float)width, h },
                     color_of(skin->judge_line));
    }
    else
    {
        DrawRectangle(lanes_left(), judge_y, width, 6, color_of(skin->judge_line));
    }
}

static int note_y(int64_t frame, int64_t now)
{
    const struct el_game_skin *skin = el_game_skin_get();
    double sec = (double)(frame - now) / chart_rate;

    return skin->judge_y - (int)(sec * scroll_speed) - skin->note_height;
}

static void note_draw(int lane, Rectangle r, Color c)
{
    const struct el_game_skin *skin = el_game_skin_get();
    int file = lane ? EL_GAME_SKIN_FILE_NOTE : EL_GAME_SKIN_FILE_SCRATCH;

    if (!lane && !texture_ready(file))
    {
        file = EL_GAME_SKIN_FILE_NOTE;
    }

    if (texture_ready(file))
    {
        texture_draw(file, r, skin->note_tint ? c : Fade(WHITE, c.a / 255.0f));
        return;
    }

    DrawRectangleRec(r, c);
}

static void ln_draw(Rectangle r, Color c)
{
    const struct el_game_skin *skin = el_game_skin_get();

    if (texture_ready(EL_GAME_SKIN_FILE_LN))
    {
        texture_draw(EL_GAME_SKIN_FILE_LN, r, skin->note_tint ? c : Fade(WHITE, c.a / 255.0f));
        return;
    }

    DrawRectangleRec(r, c);
}

static void notes_draw(int64_t now)
{
    const struct el_game_skin *skin = el_game_skin_get();
    int note_h = skin->note_height;

    if (!chart)
    {
        return;
    }

    for (size_t i = chart_first; i < chart->notes.len; i++)
    {
        const struct el_bms_note *n = &chart->notes.ptr[i];
        int y = note_y(n->frame, now);
        int top = note_y(n->end, now);

        if (top > HEIGHT)
        {
            chart_first += i == chart_first;
            continue;
        }

        if (y < -note_h)
        {
            break;
        }

        if (n->lane < 0 || n->lane >= EL_GAME_GUI_LANES)
        {
            continue;
        }

        int judge = el_game_judge_note(i);
        int held = el_game_judge_held(i);

        if (judge && judge != EL_JUDGE_POOR && !held)
        {
            continue;
        }

        float x = (float)lane_x(n->lane) + 2;
        float w = (float)lane_width(n->lane) - 4;
        Color c = judge == EL_JUDGE_POOR ? Fade(lane_color(n->lane), 0.3f) : lane_color(n->lane);

        if (held)
        {
            y = skin->judge_y - note_h;
        }

        if (n->end > n->frame)
        {
            ln_draw((Rectangle){ x, (float)top, w, (float)(y - top) }, Fade(c, held ? 0.8f : 0.45f));
            note_draw(n->lane, (Rectangle){ x, (float)top, w, (float)note_h }, c);
        }

        note_draw(n->lane, (Rectangle){ x, (float)y, w, (float)note_h }, c);
    }
}

static void judge_draw(int64_t now)
{
    const struct el_game_skin *skin = el_game_skin_get();
    const struct el_game_judge_score *s = el_game_judge_score();
    int size = skin->judge_size;
    int y = skin->judge_y - skin->judge_text_y;

    if (!chart || !s->last || now - s->last_frame > chart_rate / 2)
    {
        return;
    }

    const char *text = s->combo ? TextFormat("%s %d", el_game_judge_name(s->last), s->combo) : el_game_judge_name(s->last);
    int center = (lanes_left() + lanes_right()) / 2;

    el_game_gui_text(text, center - el_game_gui_text_width(text, size) / 2, y, size, el_game_gui_judge_color(s->last));

    if (skin->show_fast_slow && s->last != EL_JUDGE_POOR)
    {
        double ms = (double)s->last_diff * 1000 / chart_rate;
        const char *diff = ms < 0 ? TextFormat("FAST %.1f ms", -ms) : ms > 0 ? TextFormat("SLOW %.1f ms", ms) : "0.0 ms";
        Color c = ms < 0 ? color_of(skin->fast) : ms > 0 ? color_of(skin->slow) : GRAY;

        el_game_gui_text(diff, center - el_game_gui_text_width(diff, 20) / 2, y + size + 6, 20, c);
    }
}

static Color gauge_color(int above)
{
    unsigned char rgb[3];

    el_game_judge_gauge_color(el_game_judge_gauge(), above, rgb);

    return (Color){ rgb[0], rgb[1], rgb[2], 255 };
}

static void gauge_draw(void)
{
    const struct el_game_judge_score *s = el_game_judge_score();
    int width = lanes_right() - lanes_left();
    int segment = width / GAUGE_SEGMENTS;
    int lit = (int)(s->gauge / 100.0 * GAUGE_SEGMENTS + 0.5);
    int clear = (int)(el_game_judge_gauge_border() / 100.0 * GAUGE_SEGMENTS);
    int y = el_game_skin_get()->judge_y + el_game_skin_get()->gauge_y;

    for (int i = 0; i < GAUGE_SEGMENTS; i++)
    {
        Color c = gauge_color(i >= clear);

        DrawRectangle(lanes_left() + i * segment, y, segment - 2, GAUGE_H, i < lit ? c : Fade(c, 0.15f));
    }
}

static void score_draw(void)
{
    const struct el_game_judge_score *s = el_game_judge_score();
    int ex = s->counts[EL_JUDGE_PGREAT] * 2 + s->counts[EL_JUDGE_GREAT];
    Color gauge = gauge_color(s->gauge >= el_game_judge_gauge_border());
    int x = info_x();

    for (int j = EL_JUDGE_PGREAT; j < EL_JUDGE_COUNT; j++)
    {
        el_game_gui_text(TextFormat("%-7s %4d", el_game_judge_name(j), s->counts[j]), x, 260 + (j - 1) * 28, 22, el_game_gui_judge_color(j));
    }

    el_game_gui_text(TextFormat("MAX COMBO %d", s->max_combo), x, 410, 22, RAYWHITE);
    el_game_gui_text(TextFormat("EX SCORE  %d", ex), x, 438, 22, RAYWHITE);
    el_game_gui_text(TextFormat("%-9s %.1f %%", el_game_judge_gauge_name(el_game_judge_gauge()), s->gauge), x, 466, 22, gauge);
}

static void info_draw(int64_t now)
{
    int x = info_x();

    el_game_gui_text("elainable-bms", x, 40, 40, RAYWHITE);

    if (show_fps)
    {
        DrawFPS(x, 100);
    }

    if (!chart)
    {
        return;
    }

    el_game_gui_text(chart->title, x, 140, 24, RAYWHITE);
    el_game_gui_text(chart->artist, x, 170, 20, GRAY);
    el_game_gui_text(TextFormat("time %.2f s  notes %zu", (double)now / chart_rate, chart->notes.len), x, 210, 20, GRAY);
    score_draw();
}

static void background_draw(void)
{
    const struct el_game_skin *skin = el_game_skin_get();
    Texture2D t = textures[EL_GAME_SKIN_FILE_BACKGROUND];

    DrawRectangle(0, 0, WIDTH, HEIGHT, color_of(skin->background));

    if (!texture_ready(EL_GAME_SKIN_FILE_BACKGROUND))
    {
        return;
    }

    float scale = (float)WIDTH / t.width > (float)HEIGHT / t.height ? (float)WIDTH / t.width : (float)HEIGHT / t.height;
    float w = t.width * scale;
    float h = t.height * scale;

    texture_draw(EL_GAME_SKIN_FILE_BACKGROUND, (Rectangle){ (WIDTH - w) / 2, (HEIGHT - h) / 2, w, h }, WHITE);

    if (skin->background_dim > 0)
    {
        DrawRectangle(0, 0, WIDTH, HEIGHT, (Color){ 0, 0, 0, (unsigned char)(skin->background_dim > 255 ? 255 : skin->background_dim) });
    }
}

static const char *system_font(void)
{
    static char path[1024];
    FILE *p;

    if (path[0])
    {
        return path;
    }

    p = popen("fc-match -f '%{file}' 'sans-serif:style=Regular' 2>/dev/null", "r");

    if (p)
    {
        if (!fgets(path, sizeof(path), p))
        {
            path[0] = '\0';
        }

        pclose(p);
    }

    return path;
}

static void font_load(const char *path)
{
    if (!path || !path[0] || !FileExists(path))
    {
        return;
    }

    font = LoadFontEx(path, FONT_SIZE, NULL, 0);
    font_loaded = font.texture.id != 0 && font.glyphCount > 0;

    if (font_loaded)
    {
        GenTextureMipmaps(&font.texture);
        SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
    }
}

static void textures_free(void)
{
    for (int i = 0; i < EL_GAME_SKIN_FILES; i++)
    {
        if (textures[i].id)
        {
            UnloadTexture(textures[i]);
        }

        textures[i] = (Texture2D){ 0 };
    }

    if (font_loaded)
    {
        UnloadFont(font);
        font_loaded = 0;
    }
}

static void texture_filter(int file)
{
    if (textures[file].id)
    {
        int sharp = file != EL_GAME_SKIN_FILE_BACKGROUND || display_sharp;

        SetTextureFilter(textures[file], sharp ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_TRILINEAR);
    }
}

void el_game_gui_skin_apply(void)
{
    const struct el_game_skin *skin = el_game_skin_get();

    if (!IsWindowReady())
    {
        return;
    }

    textures_free();

    for (int i = 0; i < EL_GAME_SKIN_FILES; i++)
    {
        const char *path = skin->files[i];

        Image image;

        if (i == EL_GAME_SKIN_FILE_FONT || !path[0])
        {
            continue;
        }

        if (!el_game_skin_file_ok(i, path))
        {
            debug_warn("skin: refusing %s", path);
            continue;
        }

        image = LoadImage(path);

        if (image.width <= 0 || image.height <= 0 || image.width > EL_GAME_SKIN_IMAGE_MAX_SIDE || image.height > EL_GAME_SKIN_IMAGE_MAX_SIDE)
        {
            debug_warn("skin: %s is empty or larger than %d px", path, EL_GAME_SKIN_IMAGE_MAX_SIDE);
            UnloadImage(image);
            continue;
        }

        textures[i] = LoadTextureFromImage(image);
        UnloadImage(image);

        if (textures[i].id)
        {
            GenTextureMipmaps(&textures[i]);
            texture_filter(i);
        }
        else
        {
            debug_warn("skin: can not load %s", path);
        }
    }

    font_load(el_game_skin_file_ok(EL_GAME_SKIN_FILE_FONT, skin->files[EL_GAME_SKIN_FILE_FONT])
                  ? skin->files[EL_GAME_SKIN_FILE_FONT]
                  : system_font());
}

static float view_scale(void)
{
    float sw = (float)GetScreenWidth();
    float sh = (float)GetScreenHeight();

    return sw / WIDTH < sh / HEIGHT ? sw / WIDTH : sh / HEIGHT;
}

static Camera2D view_camera(void)
{
    float scale = view_scale();

    return (Camera2D){
        .offset = { ((float)GetScreenWidth() - WIDTH * scale) / 2, ((float)GetScreenHeight() - HEIGHT * scale) / 2 },
        .zoom = scale,
    };
}

void el_game_gui_clip(Rectangle r)
{
    Camera2D camera = view_camera();

    BeginScissorMode((int)(camera.offset.x + r.x * camera.zoom), (int)(camera.offset.y + r.y * camera.zoom),
                     (int)(r.width * camera.zoom + 0.5f), (int)(r.height * camera.zoom + 0.5f));
}

void el_game_gui_unclip(void)
{
    el_game_gui_clip((Rectangle){ 0, 0, WIDTH, HEIGHT });
}

Vector2 el_game_gui_mouse(void)
{
    float sw = (float)GetScreenWidth();
    float sh = (float)GetScreenHeight();
    float scale = sw / WIDTH < sh / HEIGHT ? sw / WIDTH : sh / HEIGHT;
    Vector2 m = GetMousePosition();

    return (Vector2){ (m.x - (sw - WIDTH * scale) / 2) / scale, (m.y - (sh - HEIGHT * scale) / 2) / scale };
}

void el_game_gui_init(void)
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(WIDTH, HEIGHT, "elainable-bms");
    SetExitKey(KEY_NULL);
    display_apply();
    el_game_gui_skin_apply();
}

void el_game_gui_free(void)
{
    textures_free();
    CloseWindow();
}

void el_game_gui_fullscreen(void)
{
    ToggleBorderlessWindowed();
}

int el_game_gui_is_fullscreen(void)
{
    return IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
}

void el_game_gui_chart(const struct el_bms *bms, int rate)
{
    chart = bms;
    chart_rate = rate;
    chart_first = 0;
}

static void loading_draw(float progress, const char *title)
{
    Vector2 center = { WIDTH / 2.0f, HEIGHT / 2.0f - 30 };
    float spin = (float)GetTime() * 270.0f;
    const char *percent = TextFormat("%d%%", (int)(progress * 100 + 0.5f));
    const char *label = "LOADING";

    DrawRing(center, 70, 82, 0, 360, 96, (Color){ 40, 40, 48, 255 });
    Color accent = color_of(el_game_skin_get()->accent);

    DrawRing(center, 70, 82, -90, -90 + 360 * progress, 96, accent);
    DrawRing(center, 90, 94, spin, spin + 60, 32, Fade(accent, 0.6f));

    el_game_gui_text(percent, (int)center.x - el_game_gui_text_width(percent, 32) / 2, (int)center.y - 16, 32, RAYWHITE);
    el_game_gui_text(label, (int)center.x - el_game_gui_text_width(label, 20) / 2, (int)center.y + 120, 20, GRAY);

    if (title && title[0])
    {
        el_game_gui_text(title, (int)center.x - el_game_gui_text_width(title, 28) / 2, (int)center.y + 150, 28, RAYWHITE);
    }
}

int el_game_gui_begin(void)
{
    if (WindowShouldClose())
    {
        return EL_GAME_GUI_QUIT;
    }

    if (IsKeyPressed(KEY_F11))
    {
        el_game_gui_fullscreen();
    }

    Camera2D camera = view_camera();

    BeginDrawing();
    ClearBackground(BLACK);
    BeginScissorMode((int)camera.offset.x, (int)camera.offset.y, (int)(WIDTH * camera.zoom + 0.5f), (int)(HEIGHT * camera.zoom + 0.5f));
    BeginMode2D(camera);
    background_draw();

    return IsKeyPressed(KEY_ESCAPE) ? EL_GAME_GUI_BACK : EL_GAME_GUI_CONTINUE;
}

void el_game_gui_end(void)
{
    EndMode2D();
    EndScissorMode();
    EndDrawing();
}

int el_game_gui_loading(float progress, const char *title)
{
    int state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    loading_draw(progress, title);
    el_game_gui_end();

    return state;
}

int el_game_gui_frame(int64_t now)
{
    int state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    lanes_draw();
    notes_draw(now);
    gauge_draw();
    judge_draw(now);
    info_draw(now);
    el_game_gui_end();

    return state;
}

static void display_apply(void)
{
    static const int limits[EL_GAME_FPS_COUNT] = { 0, 0, 120, 144, 240, 0 };

    if (!IsWindowReady())
    {
        return;
    }

    texture_filter(EL_GAME_SKIN_FILE_BACKGROUND);

    if (display_fps == EL_GAME_FPS_VSYNC)
    {
        SetWindowState(FLAG_VSYNC_HINT);
        SetTargetFPS(0);
        return;
    }

    ClearWindowState(FLAG_VSYNC_HINT);
    SetTargetFPS(display_fps == EL_GAME_FPS_MONITOR ? GetMonitorRefreshRate(GetCurrentMonitor()) : limits[display_fps]);
}

void el_game_gui_display(int fps, int sharp, int fps_shown)
{
    display_fps = fps >= 0 && fps < EL_GAME_FPS_COUNT ? fps : EL_GAME_FPS_MONITOR;
    display_sharp = sharp;
    show_fps = fps_shown;
    display_apply();
}

void el_game_gui_speed(int speed)
{
    scroll_speed = speed > 0 ? speed : SCROLL_SPEED;
}

int el_game_gui_speed_get(void)
{
    return scroll_speed;
}

void el_game_gui_lane(int lane, int pressed)
{
    if (lane >= 0 && lane < EL_GAME_GUI_LANES)
    {
        el_lib_async_atomic_set(&lane_down[lane], pressed);
    }
}
