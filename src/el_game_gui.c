// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_gui.h"
#include "el_debug.h"
#include "el_lib_async.h"
#include "el_bms.h"
#include "el_game_config.h"
#include "el_game_judge.h"
#include "el_game_skin.h"
#include "el_game_sfx.h"
#include "el_game_bga.h"
#include "el_game_text.h"
#include "el_game_input.h"
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIDTH 1280
#define HEIGHT 720
#define SCROLL_SPEED 800
#define GAUGE_H 18
#define GAUGE_SEGMENTS 50
#define INFO_GAP 110
#define FONT_SIZE 96
#define CJK_SIZE 64

static el_lib_async_atomic lane_down[EL_GAME_GUI_LANES];
static int scroll_speed = SCROLL_SPEED;
static int show_fps;
static int display_fps = EL_GAME_FPS_MONITOR;
static int display_sharp;

static void display_apply(void);
static const struct el_bms *chart;
static int chart_rate;
static size_t chart_first;

static char chart_title[256];
static char chart_artist[256];
static Font font;
static int font_loaded;
static Font cjk;
static int cjk_loaded;
static unsigned char *cjk_data;
static int cjk_size;
static int cjk_tried;
static int *cjk_cps;
static int cjk_count;
static int cjk_cap;
static int cjk_dirty;
static double cjk_time;
static unsigned char cjk_seen[0x110000 / 8];
static Texture2D textures[EL_GAME_SKIN_FILES];

static int texture_ready(int file);
static void texture_draw(int file, Rectangle dst, Color tint);
static Color image_tint(Color c);

static Color color_of(struct el_game_skin_color c)
{
    return (Color){ c.r, c.g, c.b, c.a };
}

static void texture_part(int file, Rectangle src, Rectangle dst, Color tint)
{
    DrawTexturePro(textures[file], src, dst, (Vector2){ 0, 0 }, 0, tint);
}

static void texture_glow(int file, Rectangle dst, Color tint)
{
    BeginBlendMode(BLEND_ADDITIVE);
    texture_draw(file, dst, tint);
    EndBlendMode();
}

static void digit_image(int digit, Rectangle dst, Color tint)
{
    Texture2D t = textures[EL_GAME_SKIN_FILE_DIGITS];
    float gw = t.width / 10.0f;

    if (digit < 0 || digit > 9)
    {
        return;
    }

    texture_part(EL_GAME_SKIN_FILE_DIGITS, (Rectangle){ digit * gw, 0, gw, (float)t.height }, dst, tint);
}

static float digits_width(int value, float h)
{
    Texture2D t = textures[EL_GAME_SKIN_FILE_DIGITS];
    float gw = h * (t.width / 10.0f) / t.height;
    int n = 1;

    for (value = value < 0 ? 0 : value; value >= 10; value /= 10)
    {
        n++;
    }

    return n * gw;
}

static void digits_draw(int value, float x, float y, float h, Color tint)
{
    Texture2D t = textures[EL_GAME_SKIN_FILE_DIGITS];
    float gw = h * (t.width / 10.0f) / t.height;
    float w = digits_width(value, h);

    value = value < 0 ? 0 : value;

    for (float px = x + w - gw; px >= x - 0.5f; px -= gw)
    {
        digit_image(value % 10, (Rectangle){ px, y, gw, h }, tint);
        value /= 10;

        if (!value)
        {
            break;
        }
    }
}

static int latin(int cp)
{
    return (cp >= 32 && cp < 127) || (cp >= 160 && cp < 384) || (cp >= 0x2000 && cp < 0x2070);
}

void el_game_gui_text_prepare(const char *text)
{
    for (const char *p = text; p && *p;)
    {
        int bytes = 0;
        int cp = GetCodepointNext(p, &bytes);

        p += bytes > 0 ? bytes : 1;

        if (latin(cp) || cp < 32 || cp >= 0x110000 || cjk_seen[cp / 8] & (1 << (cp % 8)))
        {
            continue;
        }

        if (cjk_count == cjk_cap)
        {
            int next = cjk_cap ? cjk_cap * 2 : 256;
            int *grown = realloc(cjk_cps, (size_t)next * sizeof(*cjk_cps));

            if (!grown)
            {
                return;
            }

            cjk_cps = grown;
            cjk_cap = next;
        }

        cjk_seen[cp / 8] |= (unsigned char)(1 << (cp % 8));
        cjk_cps[cjk_count++] = cp;
        cjk_dirty = 1;
    }
}

static int font_has(const Font *f, int cp)
{
    return f->glyphs && f->glyphs[GetGlyphIndex(*f, cp)].value == cp;
}

static Font glyph_font(int cp)
{
    if (font_loaded && (latin(cp) || font_has(&font, cp)))
    {
        return font;
    }

    if (cjk_loaded && font_has(&cjk, cp))
    {
        return cjk;
    }

    return font_loaded ? font : GetFontDefault();
}

static float text_run(const char *text, float x, float y, int size, Color color, int draw)
{
    float start = x;

    for (const char *p = text; p && *p;)
    {
        int bytes = 0;
        int cp = GetCodepointNext(p, &bytes);
        Font f = glyph_font(cp);
        int gi = GetGlyphIndex(f, cp);
        float scale = (float)size / (float)f.baseSize;
        float advance = f.glyphs[gi].advanceX ? (float)f.glyphs[gi].advanceX : f.recs[gi].width;

        p += bytes > 0 ? bytes : 1;

        if (draw && cp != ' ' && cp != '\t')
        {
            DrawTextCodepoint(f, cp, (Vector2){ x, y }, (float)size, color);
        }

        x += advance * scale + (font_loaded || cjk_loaded ? 1.0f : (float)size / 10);
    }

    return x - start;
}

void el_game_gui_text(const char *text, int x, int y, int size, Color color)
{
    el_game_gui_text_prepare(text);

    if (!font_loaded && !cjk_loaded)
    {
        DrawText(text, x, y, size, color);
        return;
    }

    text_run(text, (float)x, (float)y, size, color, 1);
}

int el_game_gui_text_width(const char *text, int size)
{
    el_game_gui_text_prepare(text);

    if (!font_loaded && !cjk_loaded)
    {
        return MeasureText(text, size);
    }

    return (int)text_run(text, 0, 0, size, BLANK, 0);
}

static int lane_width(int lane)
{
    return el_game_skin_lane_width(el_game_skin_get(), lane);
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

    return skin->lanes_x + el_game_skin_lane_offset(skin, lane);
}

static float wave(float x)
{
    const float pi = 3.14159265f;
    float y;

    x -= (float)(int)(x / (2 * pi)) * 2 * pi;
    x = x > pi ? x - 2 * pi : x < -pi ? x + 2 * pi : x;
    y = 4 / pi * x - 4 / (pi * pi) * x * (x < 0 ? -x : x);

    return 0.225f * (y * (y < 0 ? -y : y) - y) + y;
}

static void turntable_draw(int x, int y, int w, int h, Color c, int pressed)
{
    static float angle;
    float cx = x + w / 2.0f;
    float cy = y + h / 2.0f;
    float r = (w < h ? w : h) / 2.0f - 3;

    angle += GetFrameTime() * (pressed ? 9.0f : 1.4f);

    if (texture_ready(EL_GAME_SKIN_FILE_TURNTABLE))
    {
        Texture2D t = textures[EL_GAME_SKIN_FILE_TURNTABLE];
        float size = (float)(w < h ? w : h);
        Rectangle src = { 0, 0, (float)t.width, (float)t.height };
        Rectangle dst = { cx, cy, size, size };
        Vector2 origin = { size / 2, size / 2 };

        DrawTexturePro(t, src, dst, origin, angle * 57.29578f, WHITE);

        if (pressed)
        {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawTexturePro(t, src, dst, origin, angle * 57.29578f, Fade(c, 0.55f));
            EndBlendMode();
        }

        return;
    }

    if (pressed)
    {
        DrawCircleGradient((int)cx, (int)cy, r + 10, Fade(c, 0.45f), Fade(c, 0));
    }

    DrawCircle((int)cx, (int)cy, r, (Color){ 26, 26, 32, 255 });
    DrawRing((Vector2){ cx, cy }, r - 4, r, 0, 360, 48, pressed ? c : (Color){ 95, 95, 110, 255 });
    DrawCircle((int)cx, (int)cy, r * 0.72f, (Color){ 14, 14, 18, 255 });

    for (int i = 0; i < 4; i++)
    {
        float a = angle + i * 1.5708f;

        DrawLineEx((Vector2){ cx + wave(a + 1.5708f) * r * 0.25f, cy + wave(a) * r * 0.25f },
                   (Vector2){ cx + wave(a + 1.5708f) * r * 0.68f, cy + wave(a) * r * 0.68f }, 2.0f,
                   i ? (Color){ 60, 60, 72, 255 } : c);
    }

    DrawCircle((int)cx, (int)cy, r * 0.12f, (Color){ 160, 160, 170, 255 });
}

static void keycap_draw(int lane, int x, int y, int w, int h, Color c, int pressed)
{
    int blue = lane % 2 == 0;
    Rectangle cap = blue ? (Rectangle){ x + 5.0f, y + 4.0f, w - 10.0f, h * 0.52f }
                         : (Rectangle){ x + 4.0f, y + h * 0.36f, w - 8.0f, h * 0.6f };
    Color face = blue ? (Color){ 38, 42, 58, 255 } : (Color){ 214, 216, 224, 255 };
    Color edge = blue ? (Color){ 90, 120, 200, 255 } : (Color){ 245, 245, 250, 255 };
    int up = blue ? EL_GAME_SKIN_FILE_KEY_BLUE : EL_GAME_SKIN_FILE_KEY_WHITE;
    int down = blue ? EL_GAME_SKIN_FILE_KEY_BLUE_DOWN : EL_GAME_SKIN_FILE_KEY_WHITE_DOWN;

    if (texture_ready(up))
    {
        Rectangle cell = { (float)x, (float)y, (float)w, (float)h };

        if (pressed && texture_ready(down))
        {
            texture_draw(down, cell, WHITE);
            return;
        }

        texture_draw(up, cell, WHITE);

        if (pressed)
        {
            texture_glow(up, cell, Fade(c, 0.6f));
        }

        return;
    }

    if (pressed)
    {
        DrawRectangleRounded((Rectangle){ cap.x - 4, cap.y - 4, cap.width + 8, cap.height + 8 }, 0.3f, 6, Fade(c, 0.4f));
        face = c;
        cap.y += 2;
    }

    DrawRectangleRounded((Rectangle){ cap.x, cap.y + 3, cap.width, cap.height }, 0.25f, 6, (Color){ 0, 0, 0, 140 });
    DrawRectangleRounded(cap, 0.25f, 6, face);
    DrawRectangleRoundedLinesEx(cap, 0.25f, 6, 1.0f, edge);
}

static void deck_draw(void)
{
    const struct el_game_skin *skin = el_game_skin_get();
    int y = skin->judge_y + 8;
    int h = skin->deck_height;

    if (texture_ready(EL_GAME_SKIN_FILE_DECK))
    {
        texture_draw(EL_GAME_SKIN_FILE_DECK, (Rectangle){ (float)lanes_left(), (float)y, (float)(lanes_right() - lanes_left()), (float)h }, WHITE);
    }
    else
    {
        DrawRectangle(lanes_left(), y, lanes_right() - lanes_left(), h, (Color){ 10, 10, 14, 235 });
    }

    for (int i = 0; i < EL_GAME_GUI_LANES; i++)
    {
        int pressed = el_lib_async_atomic_get(&lane_down[i]);

        if (i)
        {
            keycap_draw(i, lane_x(i), y, lane_width(i), h, lane_color(i), pressed);
        }
        else
        {
            turntable_draw(lane_x(i), y, lane_width(i), h, lane_color(i), pressed);
        }
    }
}

static void cover_draw(void)
{
    const struct el_game_skin *skin = el_game_skin_get();
    struct el_game_skin_color p = skin->panel;
    int h = skin->judge_y * skin->lane_cover / 100;

    if (h <= 0)
    {
        return;
    }

    if (texture_ready(EL_GAME_SKIN_FILE_COVER))
    {
        Texture2D t = textures[EL_GAME_SKIN_FILE_COVER];
        float sh = (float)t.height * h / (skin->judge_y > 0 ? skin->judge_y : 1);

        sh = sh > t.height ? (float)t.height : sh;
        texture_part(EL_GAME_SKIN_FILE_COVER, (Rectangle){ 0, t.height - sh, (float)t.width, sh },
                     (Rectangle){ (float)lanes_left(), 0, (float)(lanes_right() - lanes_left()), (float)h }, WHITE);
        return;
    }

    DrawRectangle(lanes_left(), 0, lanes_right() - lanes_left(), h, (Color){ p.r, p.g, p.b, 245 });
    DrawRectangle(lanes_left(), h - 2, lanes_right() - lanes_left(), 2, color_of(skin->accent));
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

int el_game_gui_skin_image(int file, Rectangle dst, Color tint)
{
    if (file < 0 || file >= EL_GAME_SKIN_FILES || !texture_ready(file))
    {
        return 0;
    }

    texture_draw(file, dst, tint);

    return 1;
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
                texture_draw(EL_GAME_SKIN_FILE_BEAM, (Rectangle){ (float)x, (float)(judge_y - beam), (float)w, (float)beam }, image_tint(Fade(c, alpha)));
            }
            else
            {
                DrawRectangleGradientV(x, judge_y - beam, w, beam, Fade(c, 0.0f), Fade(c, alpha));
            }

            if (skin->deck_style == EL_GAME_SKIN_DECK_BARS)
            {
                DrawRectangle(x, judge_y + 8, w, skin->deck_height, c);
            }
        }
        else if (skin->deck_style == EL_GAME_SKIN_DECK_BARS)
        {
            DrawRectangle(x, judge_y + 8, w, skin->deck_height, Fade(c, 0.25f));
        }
    }

    if (skin->deck_style == EL_GAME_SKIN_DECK_TURNTABLE)
    {
        deck_draw();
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

static Color image_tint(Color c)
{
    return el_game_skin_get()->note_tint ? c : Fade(WHITE, c.a / 255.0f);
}

static int lane_file(int lane, int white, int blue, int scratch)
{
    if (!lane && texture_ready(scratch))
    {
        return scratch;
    }

    if (lane && lane % 2 == 0 && texture_ready(blue))
    {
        return blue;
    }

    return white;
}

static void note_draw(int lane, Rectangle r, Color c)
{
    int file = lane_file(lane, EL_GAME_SKIN_FILE_NOTE, EL_GAME_SKIN_FILE_NOTE_BLUE, EL_GAME_SKIN_FILE_SCRATCH);

    if (texture_ready(file))
    {
        texture_draw(file, r, image_tint(c));
        return;
    }

    DrawRectangleRec(r, c);
}

static void ln_draw(int lane, Rectangle r, Color c)
{
    int file = lane_file(lane, EL_GAME_SKIN_FILE_LN, EL_GAME_SKIN_FILE_LN_BLUE, EL_GAME_SKIN_FILE_LN_SCRATCH);

    if (texture_ready(file))
    {
        texture_draw(file, r, image_tint(c));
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
            ln_draw(n->lane, (Rectangle){ x, (float)top, w, (float)(y - top) }, Fade(c, held ? 0.8f : 0.45f));
            note_draw(n->lane, (Rectangle){ x, (float)top, w, (float)note_h }, c);
        }

        note_draw(n->lane, (Rectangle){ x, (float)y, w, (float)note_h }, c);
    }
}

static void bomb_draw(int64_t now)
{
    static const float dirs[8][2] = {
        { 0.92f, 0.38f }, { 0.38f, 0.92f }, { -0.38f, 0.92f }, { -0.92f, 0.38f },
        { -0.92f, -0.38f }, { -0.38f, -0.92f }, { 0.38f, -0.92f }, { 0.92f, -0.38f },
    };
    const struct el_game_skin *skin = el_game_skin_get();
    float scale = skin->bomb_size / 100.0f;
    double life = skin->bomb_time / 1000.0;

    if (!chart || scale <= 0 || life <= 0)
    {
        return;
    }

    BeginBlendMode(BLEND_ADDITIVE);

    for (int lane = 0; lane < EL_GAME_GUI_LANES; lane++)
    {
        int64_t frame = 0;
        int judge = el_game_judge_lane_hit(lane, &frame);
        double age = (double)(now - frame) / chart_rate;

        if (!judge || age < 0 || age > life)
        {
            continue;
        }

        float t = (float)(age / life);
        float fade = 1 - t;
        float power = judge == EL_JUDGE_PGREAT ? 1.0f : judge == EL_JUDGE_GREAT ? 0.8f : 0.5f;
        Color c = el_game_gui_judge_color(judge);
        float w = (float)lane_width(lane);
        float cx = lane_x(lane) + w / 2;
        float cy = (float)skin->judge_y + 3;
        float base = w * 0.55f * scale;

        if (texture_ready(EL_GAME_SKIN_FILE_BOMB))
        {
            float size = base * (2.4f + t * 2.0f);

            texture_draw(EL_GAME_SKIN_FILE_BOMB, (Rectangle){ cx - size / 2, cy - size / 2, size, size }, image_tint(Fade(c, fade * power)));
            continue;
        }

        DrawRectangleGradientV((int)(cx - w / 2), (int)(cy - base * 3 * fade), (int)w, (int)(base * 3 * fade),
                               Fade(c, 0), Fade(c, 0.35f * fade * power));
        DrawCircleGradient((int)cx, (int)cy, base * (1 + t * 0.6f), Fade(WHITE, 0.55f * fade * fade * power), Fade(c, 0));

        float r = base * (0.6f + t * 1.6f);

        DrawRing((Vector2){ cx, cy }, r - 1 - 3 * scale * fade, r, 0, 360, 48, Fade(c, 0.9f * fade * power));

        for (int k = 0; k < 8; k++)
        {
            const float *d = dirs[(k + lane * 3) % 8];
            float d0 = base * (0.4f + t * 1.8f);
            float d1 = d0 + base * 0.35f * fade;

            DrawLineEx((Vector2){ cx + d[0] * d0, cy + d[1] * d0 }, (Vector2){ cx + d[0] * d1, cy + d[1] * d1 },
                       2.0f * scale, Fade(c, fade * power));
        }
    }

    EndBlendMode();
}

static Color gauge_color(int above)
{
    unsigned char rgb[3];

    el_game_judge_gauge_color(el_game_judge_gauge(), above, rgb);

    return (Color){ rgb[0], rgb[1], rgb[2], 255 };
}

static void led_digit(float x, float y, float w, float h, int digit, Color on)
{
    static const unsigned char map[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
    float t = w * 0.2f;
    float half = h / 2;
    Rectangle segs[7] = {
        { x + t, y, w - 2 * t, t },
        { x + w - t, y + t, t, half - 1.5f * t },
        { x + w - t, y + half + t / 2, t, half - 1.5f * t },
        { x + t, y + h - t, w - 2 * t, t },
        { x, y + half + t / 2, t, half - 1.5f * t },
        { x, y + t, t, half - 1.5f * t },
        { x + t, y + half - t / 2, w - 2 * t, t },
    };
    int bits = digit >= 0 && digit <= 9 ? map[digit] : 0;

    for (int i = 0; i < 7; i++)
    {
        if (bits >> i & 1)
        {
            DrawRectangleRec((Rectangle){ segs[i].x - 1, segs[i].y - 1, segs[i].width + 2, segs[i].height + 2 }, Fade(on, 0.25f));
            DrawRectangleRec(segs[i], on);
        }
        else
        {
            DrawRectangleRec(segs[i], Fade(on, 0.08f));
        }
    }
}

static void led_number(int value, int digits, float x, float y, float w, float h, Color on)
{
    value = value < 0 ? 0 : value;

    for (int i = digits - 1; i >= 0; i--)
    {
        int shown = value > 0 || i == digits - 1;

        if (texture_ready(EL_GAME_SKIN_FILE_DIGITS))
        {
            if (shown)
            {
                digit_image(value % 10, (Rectangle){ x + i * w * 1.4f, y, w * 1.3f, h }, image_tint(on));
            }

            value /= 10;
            continue;
        }

        led_digit(x + i * w * 1.4f, y, w, h, shown ? value % 10 : -1, on);
        value /= 10;
    }
}

static int cabinet(void)
{
    return el_game_skin_get()->hud_style == EL_GAME_SKIN_HUD_CABINET;
}

static int hud_top(void)
{
    const struct el_game_skin *skin = el_game_skin_get();

    return skin->judge_y + 8 + skin->deck_height + 6;
}

static void text_outlined(const char *text, int x, int y, int size, Color c)
{
    int o = size / 14 + 1;

    for (int dy = -o; dy <= o; dy += o)
    {
        for (int dx = -o; dx <= o; dx += o)
        {
            if (dx || dy)
            {
                el_game_gui_text(text, x + dx, y + dy, size, (Color){ 0, 0, 0, 220 });
            }
        }
    }

    el_game_gui_text(text, x, y, size, c);
}

static void hud_draw(void)
{
    const struct el_game_skin *skin = el_game_skin_get();
    const struct el_game_judge_score *s = el_game_judge_score();
    float l = (float)lanes_left() - 10;
    float r = (float)lanes_right() + 10;
    float y = (float)hud_top();
    float h = 74;
    float gx = l + 128;
    float gw = r - 150 - gx;
    int segments = GAUGE_SEGMENTS;
    float segment = gw / segments;
    int lit = (int)(s->gauge / 100.0 * segments + 0.5);
    int clear = (int)(el_game_judge_gauge_border() / 100.0 * segments);
    int ex = s->counts[EL_JUDGE_PGREAT] * 2 + s->counts[EL_JUDGE_GREAT];
    Color score = { 255, 80, 60, 255 };
    int panel = texture_ready(EL_GAME_SKIN_FILE_HUD);

    if (panel)
    {
        texture_draw(EL_GAME_SKIN_FILE_HUD, (Rectangle){ l, y, r - l, h }, WHITE);
    }
    else
    {
        DrawRectangleGradientH((int)l, 0, 10, (int)(y + h), (Color){ 50, 52, 64, 255 }, (Color){ 150, 154, 172, 255 });
        DrawRectangleGradientH((int)r - 10, 0, 10, (int)(y + h), (Color){ 150, 154, 172, 255 }, (Color){ 50, 52, 64, 255 });
        DrawRectangle((int)l + 9, 0, 1, (int)y, Fade(WHITE, 0.4f));
        DrawRectangle((int)r - 10, 0, 1, (int)y, Fade(WHITE, 0.4f));

        DrawRectangle((int)l, (int)(y + h), (int)(r - l), HEIGHT - (int)(y + h), color_of(skin->background));
        DrawRectangleGradientV((int)l, (int)y, (int)(r - l), (int)h, (Color){ 40, 42, 54, 255 }, (Color){ 10, 10, 16, 255 });
        DrawRectangle((int)l, (int)y, (int)(r - l), 2, color_of(skin->accent));
        DrawRectangleLinesEx((Rectangle){ l, y, r - l, h }, 1, (Color){ 90, 94, 112, 255 });
    }

    el_game_gui_text("SCORE", (int)l + 14, (int)y + 8, 12, GRAY);
    led_number(ex, 5, l + 14, y + 26, 15, 30, score);

    el_game_gui_text(el_game_judge_gauge_name(el_game_judge_gauge()), (int)gx, (int)y + 8, 12, GRAY);

    if (!panel)
    {
        DrawRectangle((int)gx - 2, (int)y + 24, (int)gw + 4, 22, (Color){ 0, 0, 0, 200 });
    }

    for (int i = 0; i < segments; i++)
    {
        Color c = gauge_color(i >= clear);
        Rectangle seg = { gx + i * segment, y + 26, segment - 1, 18 };

        if (texture_ready(EL_GAME_SKIN_FILE_GAUGE))
        {
            texture_draw(EL_GAME_SKIN_FILE_GAUGE, seg, i < lit ? c : Fade(c, 0.12f));
            continue;
        }

        DrawRectangle((int)seg.x, (int)seg.y, (int)seg.width, (int)seg.height, i < lit ? c : Fade(c, 0.12f));
    }

    led_number((int)(s->gauge + 0.5), 3, gx, y + 52, 8, 14, gauge_color(s->gauge >= el_game_judge_gauge_border()));
    el_game_gui_text("%", (int)(gx + 3 * 8 * 1.4f + 2), (int)y + 52, 14, GRAY);

    el_game_gui_text("COMBO", (int)(r - 136), (int)y + 8, 12, GRAY);
    led_number(s->combo, 4, r - 136, y + 26, 15, 30, (Color){ 255, 210, 70, 255 });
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

    int center = (lanes_left() + lanes_right()) / 2;

    if (texture_ready(EL_GAME_SKIN_FILE_JUDGE) && s->last >= EL_JUDGE_PGREAT && s->last <= EL_JUDGE_POOR)
    {
        Texture2D t = textures[EL_GAME_SKIN_FILE_JUDGE];
        float rh = t.height / 5.0f;
        float jh = (float)size;
        float jw = jh * t.width / rh;
        int digits = texture_ready(EL_GAME_SKIN_FILE_DIGITS);
        int combo = s->combo > 1 && s->last != EL_JUDGE_POOR && s->last != EL_JUDGE_BAD;
        const char *ctext = TextFormat("%d", s->combo);
        float cw = !combo ? 0 : digits ? digits_width(s->combo, jh) : (float)el_game_gui_text_width(ctext, size);
        float gap = combo ? jh * 0.3f : 0;
        float x = center - (jw + gap + cw) / 2;
        int flash = s->last == EL_JUDGE_PGREAT && (now / (chart_rate / 30 + 1)) % 2;
        Color tint = flash ? Fade(WHITE, 0.7f) : WHITE;

        texture_part(EL_GAME_SKIN_FILE_JUDGE, (Rectangle){ 0, (s->last - EL_JUDGE_PGREAT) * rh, (float)t.width, rh },
                     (Rectangle){ x, (float)y, jw, jh }, tint);

        if (combo && digits)
        {
            digits_draw(s->combo, x + jw + gap, (float)y, jh, image_tint(el_game_gui_judge_color(s->last)));
        }
        else if (combo)
        {
            text_outlined(ctext, (int)(x + jw + gap), y, size, el_game_gui_judge_color(s->last));
        }
    }
    else if (cabinet())
    {
        const char *word = el_game_judge_name(s->last);
        const char *combo = TextFormat("%d", s->combo);

        text_outlined(word, center - el_game_gui_text_width(word, size) / 2, y, size, el_game_gui_judge_color(s->last));

        if (s->combo > 1)
        {
            text_outlined(combo, center - el_game_gui_text_width(combo, size + 12) / 2, y - size - 16, size + 12, RAYWHITE);
        }
    }
    else
    {
        const char *text = s->combo ? TextFormat("%s %d", el_game_judge_name(s->last), s->combo) : el_game_judge_name(s->last);

        el_game_gui_text(text, center - el_game_gui_text_width(text, size) / 2, y, size, el_game_gui_judge_color(s->last));
    }

    if (skin->show_fast_slow && s->last != EL_JUDGE_POOR)
    {
        double ms = (double)s->last_diff * 1000 / chart_rate;
        const char *diff = ms < 0 ? TextFormat("FAST %.1f ms", -ms) : ms > 0 ? TextFormat("SLOW %.1f ms", ms) : "0.0 ms";
        Color c = ms < 0 ? color_of(skin->fast) : ms > 0 ? color_of(skin->slow) : GRAY;

        el_game_gui_text(diff, center - el_game_gui_text_width(diff, 20) / 2, y + size + 6, 20, c);
    }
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

        if (texture_ready(EL_GAME_SKIN_FILE_GAUGE))
        {
            texture_draw(EL_GAME_SKIN_FILE_GAUGE, (Rectangle){ (float)(lanes_left() + i * segment), (float)y, (float)(segment - 2), GAUGE_H },
                         i < lit ? c : Fade(c, 0.15f));
            continue;
        }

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

    if (cabinet())
    {
        return;
    }

    el_game_gui_text(TextFormat("EX SCORE  %d", ex), x, 438, 22, RAYWHITE);
    el_game_gui_text(TextFormat("%-9s %.1f %%", el_game_judge_gauge_name(el_game_judge_gauge()), s->gauge), x, 466, 22, gauge);
}

static Rectangle bga_area(void)
{
    int left_side = (lanes_left() + lanes_right()) / 2 >= WIDTH / 2;
    float x0 = left_side ? 40.0f : (float)lanes_right() + 60;
    float x1 = left_side ? (float)lanes_left() - 60 : WIDTH - 40.0f;
    float size = x1 - x0 < 470 ? x1 - x0 : 470;

    return (Rectangle){ x0 + (x1 - x0 - size) / 2, 112, size, size };
}

static int bga_shown(void)
{
    return chart && el_game_skin_get()->bga_show && el_game_bga_active() && bga_area().width > 120;
}

static void bga_draw(int64_t now)
{
    const struct el_game_skin *skin = el_game_skin_get();
    const struct el_game_judge_score *s = el_game_judge_score();
    Rectangle area = bga_area();
    int poor = s->last == EL_JUDGE_POOR && now - s->last_frame < chart_rate / 2;

    el_game_bga_draw(now, area, poor);

    if (skin->bga_dim > 0)
    {
        DrawRectangleRec(area, (Color){ 0, 0, 0, (unsigned char)skin->bga_dim });
    }

    DrawRectangleLinesEx((Rectangle){ area.x - 1, area.y - 1, area.width + 2, area.height + 2 }, 1, Fade(WHITE, 0.2f));
}

static void info_bga_draw(int64_t now)
{
    const struct el_game_judge_score *s = el_game_judge_score();
    Rectangle area = bga_area();
    int x = (int)area.x;
    int y = (int)(area.y + area.height + 16);

    el_game_gui_text(chart_title, x, 40, 24, RAYWHITE);
    el_game_gui_text(chart_artist, x, 72, 18, GRAY);
    bga_draw(now);

    for (int j = EL_JUDGE_PGREAT; j < EL_JUDGE_COUNT; j++)
    {
        el_game_gui_text(TextFormat("%s %d", el_game_judge_name(j), s->counts[j]), x + (j - 1) * (int)(area.width / 5), y, 16,
                         el_game_gui_judge_color(j));
    }

    if (!cabinet())
    {
        int ex = s->counts[EL_JUDGE_PGREAT] * 2 + s->counts[EL_JUDGE_GREAT];

        el_game_gui_text(TextFormat("EX %d   MAX COMBO %d   %s %.1f %%", ex, s->max_combo, el_game_judge_gauge_name(el_game_judge_gauge()), s->gauge),
                         x, y + 26, 16, LIGHTGRAY);
    }
}

static void info_draw(int64_t now)
{
    int x = info_x();

    if (bga_shown())
    {
        info_bga_draw(now);

        if (show_fps)
        {
            DrawFPS(x, 8);
        }

        return;
    }

    el_game_gui_text("elainable-bms", x, 40, 40, RAYWHITE);

    if (show_fps)
    {
        DrawFPS(x, 100);
    }

    if (!chart)
    {
        return;
    }

    el_game_gui_text(chart_title, x, 140, 24, RAYWHITE);
    el_game_gui_text(chart_artist, x, 170, 20, GRAY);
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
    static int codepoints[95 + 224 + 112];
    int count = 0;

    if (!path || !path[0] || !FileExists(path))
    {
        return;
    }

    for (int cp = 0; cp < 0x2070 && count < (int)(sizeof(codepoints) / sizeof(codepoints[0])); cp++)
    {
        if (latin(cp))
        {
            codepoints[count++] = cp;
        }
    }

    font = LoadFontEx(path, FONT_SIZE, codepoints, count);
    font_loaded = font.texture.id != 0 && font.glyphCount > 0;

    if (font_loaded)
    {
        GenTextureMipmaps(&font.texture);
        SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
    }
}

static const char *cjk_font_path(void)
{
    static char path[1024];
    FILE *p;

    if (path[0])
    {
        return path;
    }

    p = popen("fc-match -f '%{file}' 'sans-serif:lang=ja' 2>/dev/null", "r");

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

static unsigned be32(const unsigned char *p)
{
    return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3];
}

static void cjk_open(void)
{
    const char *path;

    if (cjk_tried)
    {
        return;
    }

    cjk_tried = 1;
    path = cjk_font_path();

    if (!path[0] || !FileExists(path) || !(cjk_data = LoadFileData(path, &cjk_size)))
    {
        debug_warn("font: no CJK font found, titles in Japanese or Korean show as boxes");
        return;
    }

    if (cjk_size > 16 && !memcmp(cjk_data, "ttcf", 4))
    {
        unsigned offset = be32(cjk_data + 12);
        unsigned tables = offset + 6 < (unsigned)cjk_size ? (unsigned)cjk_data[offset + 4] << 8 | cjk_data[offset + 5] : 0;
        unsigned directory = 12 + 16 * tables;

        if (!tables || offset + directory > (unsigned)cjk_size)
        {
            UnloadFileData(cjk_data);
            cjk_data = NULL;
            return;
        }

        memmove(cjk_data, cjk_data + offset, directory);
    }
}

static void cjk_reload(void)
{
    if (!cjk_dirty || GetTime() - cjk_time < 0.1)
    {
        return;
    }

    cjk_open();
    cjk_dirty = 0;
    cjk_time = GetTime();

    if (!cjk_data || !cjk_count)
    {
        return;
    }

    if (cjk_loaded)
    {
        UnloadFont(cjk);
    }

    cjk = LoadFontFromMemory(".otf", cjk_data, cjk_size, CJK_SIZE, cjk_cps, cjk_count);
    cjk_loaded = cjk.texture.id != 0 && cjk.glyphCount > 0;

    if (cjk_loaded)
    {
        GenTextureMipmaps(&cjk.texture);
        SetTextureFilter(cjk.texture, TEXTURE_FILTER_TRILINEAR);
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

        if (i == EL_GAME_SKIN_FILE_FONT || el_game_skin_file_is_sound(i) || !path[0])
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
            SetTextureWrap(textures[i], TEXTURE_WRAP_CLAMP);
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
    el_game_sfx_apply();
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

    if (cjk_loaded)
    {
        UnloadFont(cjk);
        cjk_loaded = 0;
    }

    UnloadFileData(cjk_data);
    cjk_data = NULL;
    free(cjk_cps);
    cjk_cps = NULL;
    cjk_count = 0;
    cjk_cap = 0;
    memset(cjk_seen, 0, sizeof(cjk_seen));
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
    snprintf(chart_title, sizeof(chart_title), "%s", bms ? bms->title : "");
    snprintf(chart_artist, sizeof(chart_artist), "%s", bms ? bms->artist : "");
    el_game_text_utf8(chart_title, sizeof(chart_title));
    el_game_text_utf8(chart_artist, sizeof(chart_artist));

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

    el_game_input_window_poll();
    cjk_reload();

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
    cover_draw();
    bomb_draw(now);

    if (cabinet())
    {
        hud_draw();
    }
    else
    {
        gauge_draw();
    }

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
