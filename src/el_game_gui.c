// made by Claude

#include "el_game_gui.h"
#include "el_lib_async.h"
#include "el_bms.h"
#include "el_game_config.h"
#include "el_game_judge.h"
#include <raylib.h>

#define WIDTH 1280
#define HEIGHT 720
#define SCRATCH_WIDTH 90
#define KEY_WIDTH 60
#define JUDGE_Y (HEIGHT - 120)
#define LANES_X 80
#define NOTE_HEIGHT 12
#define SCROLL_SPEED 800
#define GAUGE_Y (HEIGHT - 50)
#define GAUGE_H 18
#define GAUGE_SEGMENTS 50

static el_lib_async_atomic lane_down[EL_GAME_GUI_LANES];
static int scroll_speed = SCROLL_SPEED;
static int show_fps;
static int display_fps = EL_GAME_FPS_MONITOR;
static int display_sharp;

static void display_apply(void);
static RenderTexture2D target;
static const struct el_bms *chart;
static int chart_rate;
static size_t chart_first;

static int lane_width(int lane)
{
    return lane ? KEY_WIDTH : SCRATCH_WIDTH;
}

static Color lane_color(int lane)
{
    if (!lane)
    {
        return (Color){ 200, 60, 60, 255 };
    }

    return lane % 2 ? RAYWHITE : (Color){ 80, 140, 255, 255 };
}

static int lane_x(int lane)
{
    int x = LANES_X;

    for (int i = 0; i < lane; i++)
    {
        x += lane_width(i);
    }

    return x;
}

static void lanes_draw(void)
{
    int x = LANES_X;

    for (int i = 0; i < EL_GAME_GUI_LANES; i++)
    {
        int w = lane_width(i);
        Color c = lane_color(i);

        DrawRectangle(x, 0, w, HEIGHT, (Color){ 20, 20, 24, 255 });
        DrawRectangleLines(x, 0, w, HEIGHT, (Color){ 50, 50, 60, 255 });

        if (el_lib_async_atomic_get(&lane_down[i]))
        {
            DrawRectangleGradientV(x, JUDGE_Y - 240, w, 240, Fade(c, 0.0f), Fade(c, 0.5f));
            DrawRectangle(x, JUDGE_Y + 8, w, 40, c);
        }
        else
        {
            DrawRectangle(x, JUDGE_Y + 8, w, 40, Fade(c, 0.25f));
        }

        x += w;
    }

    DrawRectangle(LANES_X, JUDGE_Y, x - LANES_X, 6, RED);
}

static int note_y(int64_t frame, int64_t now)
{
    double sec = (double)(frame - now) / chart_rate;

    return JUDGE_Y - (int)(sec * scroll_speed) - NOTE_HEIGHT;
}

static void notes_draw(int64_t now)
{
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

        if (y < -NOTE_HEIGHT)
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

        int x = lane_x(n->lane) + 2;
        int w = lane_width(n->lane) - 4;
        Color c = judge == EL_JUDGE_POOR ? Fade(lane_color(n->lane), 0.3f) : lane_color(n->lane);

        if (held)
        {
            y = JUDGE_Y - NOTE_HEIGHT;
        }

        if (n->end > n->frame)
        {
            DrawRectangle(x, top, w, y - top, Fade(c, held ? 0.8f : 0.45f));
            DrawRectangle(x, top, w, NOTE_HEIGHT, c);
        }

        DrawRectangle(x, y, w, NOTE_HEIGHT, c);
    }
}

static Color judge_color(int judge)
{
    switch (judge)
    {
    case EL_JUDGE_PGREAT: return SKYBLUE;
    case EL_JUDGE_GREAT: return GOLD;
    case EL_JUDGE_GOOD: return GREEN;
    case EL_JUDGE_BAD: return PURPLE;
    }

    return RED;
}

static void judge_draw(int64_t now)
{
    const struct el_game_judge_score *s = el_game_judge_score();

    if (!chart || !s->last || now - s->last_frame > chart_rate / 2)
    {
        return;
    }

    const char *text = s->combo ? TextFormat("%s %d", el_game_judge_name(s->last), s->combo) : el_game_judge_name(s->last);
    int center = (LANES_X + lane_x(EL_GAME_GUI_LANES)) / 2;
    int w = MeasureText(text, 36);

    DrawText(text, center - w / 2, JUDGE_Y - 220, 36, judge_color(s->last));

    if (s->last != EL_JUDGE_POOR)
    {
        double ms = (double)s->last_diff * 1000 / chart_rate;
        const char *diff = ms < 0 ? TextFormat("FAST %.1f ms", -ms) : ms > 0 ? TextFormat("SLOW %.1f ms", ms) : "0.0 ms";
        Color c = ms < 0 ? (Color){ 80, 160, 255, 255 } : ms > 0 ? (Color){ 255, 80, 80, 255 } : GRAY;

        DrawText(diff, center - MeasureText(diff, 20) / 2, JUDGE_Y - 178, 20, c);
    }
}

static void gauge_draw(void)
{
    const struct el_game_judge_score *s = el_game_judge_score();
    int width = lane_x(EL_GAME_GUI_LANES) - LANES_X;
    int segment = width / GAUGE_SEGMENTS;
    int lit = (int)(s->gauge / 100.0 * GAUGE_SEGMENTS + 0.5);
    int clear = (int)(EL_GAME_JUDGE_GAUGE_CLEAR / 100.0 * GAUGE_SEGMENTS);

    for (int i = 0; i < GAUGE_SEGMENTS; i++)
    {
        Color c = i < clear ? SKYBLUE : RED;

        DrawRectangle(LANES_X + i * segment, GAUGE_Y, segment - 2, GAUGE_H, i < lit ? c : Fade(c, 0.15f));
    }
}

static void score_draw(void)
{
    const struct el_game_judge_score *s = el_game_judge_score();
    int ex = s->counts[EL_JUDGE_PGREAT] * 2 + s->counts[EL_JUDGE_GREAT];
    Color gauge = s->gauge >= EL_GAME_JUDGE_GAUGE_CLEAR ? RED : SKYBLUE;

    for (int j = EL_JUDGE_PGREAT; j < EL_JUDGE_COUNT; j++)
    {
        DrawText(TextFormat("%-7s %4d", el_game_judge_name(j), s->counts[j]), 700, 260 + (j - 1) * 28, 22, judge_color(j));
    }

    DrawText(TextFormat("MAX COMBO %d", s->max_combo), 700, 410, 22, RAYWHITE);
    DrawText(TextFormat("EX SCORE  %d", ex), 700, 438, 22, RAYWHITE);
    DrawText(TextFormat("GROOVE    %.1f %%", s->gauge), 700, 466, 22, gauge);
}

static void info_draw(int64_t now)
{
    DrawText("elainable-bms", 700, 40, 40, RAYWHITE);
    if (show_fps)
    {
        DrawFPS(700, 100);
    }

    if (!chart)
    {
        return;
    }

    DrawText(TextFormat("%s", chart->title), 700, 140, 24, RAYWHITE);
    DrawText(TextFormat("%s", chart->artist), 700, 170, 20, GRAY);
    DrawText(TextFormat("time %.2f s  notes %zu", (double)now / chart_rate, chart->notes.len), 700, 210, 20, GRAY);
    score_draw();
}

static void target_draw(void)
{
    float sw = (float)GetScreenWidth();
    float sh = (float)GetScreenHeight();
    float scale = sw / WIDTH < sh / HEIGHT ? sw / WIDTH : sh / HEIGHT;
    Rectangle src = { 0, 0, WIDTH, -HEIGHT };
    Rectangle dst = { (sw - WIDTH * scale) / 2, (sh - HEIGHT * scale) / 2, WIDTH * scale, HEIGHT * scale };

    DrawTexturePro(target.texture, src, dst, (Vector2){ 0, 0 }, 0, WHITE);
}

void el_game_gui_init(void)
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(WIDTH, HEIGHT, "elainable-bms");
    SetExitKey(KEY_NULL);
    target = LoadRenderTexture(WIDTH, HEIGHT);
    display_apply();
}

void el_game_gui_free(void)
{
    UnloadRenderTexture(target);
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
    DrawRing(center, 70, 82, -90, -90 + 360 * progress, 96, SKYBLUE);
    DrawRing(center, 90, 94, spin, spin + 60, 32, Fade(SKYBLUE, 0.6f));

    DrawText(percent, (int)center.x - MeasureText(percent, 32) / 2, (int)center.y - 16, 32, RAYWHITE);
    DrawText(label, (int)center.x - MeasureText(label, 20) / 2, (int)center.y + 120, 20, GRAY);

    if (title && title[0])
    {
        DrawText(title, (int)center.x - MeasureText(title, 28) / 2, (int)center.y + 150, 28, RAYWHITE);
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

    BeginTextureMode(target);
    ClearBackground(BLACK);

    return IsKeyPressed(KEY_ESCAPE) ? EL_GAME_GUI_BACK : EL_GAME_GUI_CONTINUE;
}

void el_game_gui_end(void)
{
    EndTextureMode();

    BeginDrawing();
    ClearBackground(BLACK);
    target_draw();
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

    SetTextureFilter(target.texture, display_sharp ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);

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
