// made by Claude

#include "el_game_result.h"
#include "el_game_gui.h"
#include <raylib.h>
#include <stdio.h>
#include <string.h>

#define CENTER_X 640
#define LEFT_X 120
#define RIGHT_X 700

static const char *ranks[] = { "F", "E", "D", "C", "B", "A", "AA", "AAA" };

static Color judge_color(int judge)
{
    return el_game_gui_judge_color(judge);
}

static Color rank_color(const char *rank)
{
    if (!strcmp(rank, "AAA"))
    {
        return GOLD;
    }

    if (!strcmp(rank, "AA") || !strcmp(rank, "A"))
    {
        return SKYBLUE;
    }

    return LIGHTGRAY;
}

int el_game_result_lamp(const struct el_game_result *r)
{
    static const int lamps[EL_GAME_GAUGE_COUNT] = {
        EL_GAME_LAMP_ASSIST, EL_GAME_LAMP_EASY, EL_GAME_LAMP_CLEAR, EL_GAME_LAMP_HARD, EL_GAME_LAMP_EX_HARD, EL_GAME_LAMP_HAZARD,
    };

    if (!r->clear)
    {
        return EL_GAME_LAMP_FAILED;
    }

    if (r->full_combo)
    {
        return EL_GAME_LAMP_FULL_COMBO;
    }

    return r->gauge_type >= 0 && r->gauge_type < EL_GAME_GAUGE_COUNT ? lamps[r->gauge_type] : EL_GAME_LAMP_CLEAR;
}

void el_game_result_record(struct el_game_result *r, const char *file)
{
    struct el_game_record play = {
        .hash = el_game_record_hash(file),
        .ex = r->ex,
        .max_ex = r->notes * 2,
        .lamp = r->lamp,
        .max_combo = r->max_combo,
        .misses = r->counts[EL_JUDGE_BAD] + r->counts[EL_JUDGE_POOR],
    };

    r->recorded = !el_game_record_submit(&play, &r->news);
}

static float root(float x)
{
    float r = x > 1 ? x : 1;

    if (x <= 0)
    {
        return 0;
    }

    for (int i = 0; i < 24; i++)
    {
        r = 0.5f * (r + x / r);
    }

    return r;
}

static int bin_of(float ms)
{
    int bin = (int)(ms / EL_GAME_RESULT_BIN_MS + 1000.5f) - 1000 + EL_GAME_RESULT_BINS / 2;

    return bin < 0 ? 0 : bin >= EL_GAME_RESULT_BINS ? EL_GAME_RESULT_BINS - 1 : bin;
}

static void stats_make(struct el_game_result_stats *st)
{
    size_t count;
    const struct el_game_judge_hit *h = el_game_judge_hits(&count);
    int64_t length = el_game_judge_length();
    double sum = 0;
    double squares = 0;
    double lane_sum[EL_GAME_RESULT_LANES] = { 0 };
    int lane_hits[EL_GAME_RESULT_LANES] = { 0 };
    float last_gauge = count ? h[0].gauge : 0;

    st->border = el_game_judge_gauge_border();

    for (int i = 0; i < EL_GAME_RESULT_TIMELINE; i++)
    {
        st->timeline_gauge[i] = -1;
    }

    for (size_t i = 0; h && i < count; i++)
    {
        int lane = h[i].lane;
        int seg = length > 0 ? (int)(h[i].frame * EL_GAME_RESULT_TIMELINE / (length + 1)) : 0;

        seg = seg < 0 ? 0 : seg >= EL_GAME_RESULT_TIMELINE ? EL_GAME_RESULT_TIMELINE - 1 : seg;

        if (h[i].judge > st->timeline_judge[seg])
        {
            st->timeline_judge[seg] = h[i].judge;
        }

        st->timeline_gauge[seg] = h[i].gauge;

        if (lane >= 0 && lane < EL_GAME_RESULT_LANES)
        {
            st->lane_notes[lane]++;
            st->lane_pgreat[lane] += h[i].judge == EL_JUDGE_PGREAT;
            st->lane_miss[lane] += h[i].judge >= EL_JUDGE_BAD;
        }

        if (h[i].judge == EL_JUDGE_POOR)
        {
            continue;
        }

        st->hits++;
        sum += h[i].diff_ms;
        squares += (double)h[i].diff_ms * h[i].diff_ms;
        st->early += h[i].diff_ms < 0;
        st->late += h[i].diff_ms > 0;
        st->hist[bin_of(h[i].diff_ms)]++;

        if (lane >= 0 && lane < EL_GAME_RESULT_LANES)
        {
            lane_sum[lane] += h[i].diff_ms;
            lane_hits[lane]++;
        }
    }

    if (st->hits)
    {
        st->mean_ms = (float)(sum / st->hits);
        st->stddev_ms = root((float)(squares / st->hits) - st->mean_ms * st->mean_ms);
    }

    for (int l = 0; l < EL_GAME_RESULT_LANES; l++)
    {
        st->lane_mean_ms[l] = lane_hits[l] ? (float)(lane_sum[l] / lane_hits[l]) : 0;
    }

    for (int i = 0; i < EL_GAME_RESULT_TIMELINE; i++)
    {
        if (st->timeline_gauge[i] < 0)
        {
            st->timeline_gauge[i] = last_gauge;
        }

        last_gauge = st->timeline_gauge[i];
    }
}

void el_game_result_make(struct el_game_result *out, const char *title, const char *artist, int notes)
{
    const struct el_game_judge_score *s = el_game_judge_score();

    memset(out, 0, sizeof(*out));
    snprintf(out->title, sizeof(out->title), "%s", title ? title : "");
    snprintf(out->artist, sizeof(out->artist), "%s", artist ? artist : "");
    memcpy(out->counts, s->counts, sizeof(out->counts));

    out->notes = notes;
    out->max_combo = s->max_combo;
    out->fast = s->fast;
    out->slow = s->slow;
    out->ex = s->counts[EL_JUDGE_PGREAT] * 2 + s->counts[EL_JUDGE_GREAT];
    out->gauge = s->gauge;
    out->clear = el_game_judge_clear();
    out->gauge_type = el_game_judge_gauge();
    out->full_combo = notes > 0 && !s->counts[EL_JUDGE_BAD] && !s->counts[EL_JUDGE_POOR];
    out->lamp = el_game_result_lamp(out);
    stats_make(&out->stats);
}

const char *el_game_result_rank(const struct el_game_result *result)
{
    int max = result->notes * 2;

    if (max <= 0)
    {
        return ranks[0];
    }

    int step = result->ex * 9 / max;

    if (step < 1)
    {
        return ranks[0];
    }

    return ranks[step > 8 ? 7 : step - 1];
}

static void text_center(const char *text, int y, int size, Color color)
{
    el_game_gui_text(text, CENTER_X - el_game_gui_text_width(text, size) / 2, y, size, color);
}

static const char *lamp_name(const struct el_game_result *r)
{
    static const char *names[EL_GAME_GAUGE_COUNT] = {
        "ASSIST CLEAR", "EASY CLEAR", "CLEAR", "HARD CLEAR", "EX-HARD CLEAR", "HAZARD CLEAR",
    };

    if (!r->clear)
    {
        return "FAILED";
    }

    return r->full_combo ? "FULL COMBO" : names[r->gauge_type];
}

static Color lamp_color(const struct el_game_result *r)
{
    unsigned char rgb[3];

    if (!r->clear)
    {
        return RED;
    }

    if (r->full_combo)
    {
        return (Color){ 120, 255, 240, 255 };
    }

    el_game_judge_gauge_color(r->gauge_type, 1, rgb);

    return r->gauge_type == EL_GAME_GAUGE_NORMAL ? GOLD : (Color){ rgb[0], rgb[1], rgb[2], 255 };
}

static void badge(const char *text, int x, int y, Color c)
{
    int w = el_game_gui_text_width(text, 16) + 20;

    DrawRectangleRounded((Rectangle){ (float)x, (float)y, (float)w, 24 }, 1.0f, 8, Fade(c, 0.22f));
    el_game_gui_text(text, x + 10, y + 4, 16, c);
}

static void record_draw(const struct el_game_result *r)
{
    const struct el_game_record_news *n = &r->news;
    int misses = r->counts[EL_JUDGE_BAD] + r->counts[EL_JUDGE_POOR];
    Color gold = { 255, 210, 90, 255 };
    int ex_x = LEFT_X + el_game_gui_text_width(TextFormat("EX SCORE  %d / %d", r->ex, r->notes * 2), 26) + 16;
    int miss_x = LEFT_X + el_game_gui_text_width(TextFormat("MISS COUNT  %d", misses), 26) + 16;

    if (!r->recorded)
    {
        return;
    }

    if (n->new_ex)
    {
        badge(n->played_before ? TextFormat("NEW RECORD  +%d", r->ex - n->old_ex) : "NEW RECORD", ex_x, 422, gold);
    }
    else if (n->played_before)
    {
        el_game_gui_text(TextFormat("best %d  (%+d)", n->old_ex, r->ex - n->old_ex), ex_x, 426, 18, GRAY);
    }

    if (n->new_lamp && n->played_before && n->old_lamp > EL_GAME_LAMP_NONE)
    {
        badge(TextFormat("NEW  was %s", el_game_record_lamp_name(n->old_lamp)), LEFT_X + 300, 350, gold);
    }

    if (n->played_before && n->new_misses && misses < n->old_misses)
    {
        badge(TextFormat("BEST  -%d", n->old_misses - misses), miss_x, 548, gold);
    }
    else if (n->played_before)
    {
        el_game_gui_text(TextFormat("best %d", n->old_misses), miss_x, 552, 18, GRAY);
    }
}

static void result_draw(const struct el_game_result *r)
{
    const char *rank = el_game_result_rank(r);
    int max = r->notes * 2;
    double percent = max ? 100.0 * r->ex / max : 0;

    text_center("RESULT", 40, 40, RAYWHITE);
    text_center(r->title, 100, 28, RAYWHITE);
    text_center(r->artist, 136, 20, GRAY);

    el_game_gui_text(rank, LEFT_X, 220, 160, rank_color(rank));
    int lamp_size = 48;

    while (lamp_size > 20 && el_game_gui_text_width(lamp_name(r), lamp_size) > RIGHT_X - (LEFT_X + 300) - 30)
    {
        lamp_size -= 2;
    }

    el_game_gui_text(lamp_name(r), LEFT_X + 300, 250 + (48 - lamp_size) / 2, lamp_size, lamp_color(r));
    el_game_gui_text(TextFormat("%s %.1f %%", el_game_judge_gauge_name(r->gauge_type), r->gauge), LEFT_X + 300, 310, 24, LIGHTGRAY);
    el_game_gui_text(TextFormat("EX SCORE  %d / %d", r->ex, max), LEFT_X, 420, 26, RAYWHITE);
    el_game_gui_text(TextFormat("%.2f %%", percent), LEFT_X, 456, 26, LIGHTGRAY);
    el_game_gui_text(TextFormat("MAX COMBO  %d / %d", r->max_combo, r->notes), LEFT_X, 510, 26, RAYWHITE);
    el_game_gui_text(TextFormat("MISS COUNT  %d", r->counts[EL_JUDGE_BAD] + r->counts[EL_JUDGE_POOR]), LEFT_X, 546, 26, RAYWHITE);
    record_draw(r);

    for (int j = EL_JUDGE_PGREAT; j < EL_JUDGE_COUNT; j++)
    {
        int y = 220 + (j - EL_JUDGE_PGREAT) * 44;

        el_game_gui_text(el_game_judge_name(j), RIGHT_X, y, 30, judge_color(j));
        el_game_gui_text(TextFormat("%5d", r->counts[j]), RIGHT_X + 220, y, 30, RAYWHITE);
    }

    el_game_gui_text("FAST", RIGHT_X, 466, 26, (Color){ 80, 160, 255, 255 });
    el_game_gui_text(TextFormat("%5d", r->fast), RIGHT_X + 220, 466, 26, RAYWHITE);
    el_game_gui_text("SLOW", RIGHT_X, 502, 26, (Color){ 255, 80, 80, 255 });
    el_game_gui_text(TextFormat("%5d", r->slow), RIGHT_X + 220, 502, 26, RAYWHITE);

    text_center("ENTER continue     RIGHT judgement details", 660, 20, GRAY);
}

static void label(const char *text, int x, int y)
{
    el_game_gui_text(text, x, y, 16, GRAY);
}

static Color ms_color(float ms)
{
    float a = ms < 0 ? -ms : ms;

    return judge_color(a <= 20 ? EL_JUDGE_PGREAT : a <= 60 ? EL_JUDGE_GREAT : a <= 120 ? EL_JUDGE_GOOD : EL_JUDGE_BAD);
}

static void histogram_draw(const struct el_game_result_stats *st, Rectangle r)
{
    static const int windows[3] = { 120, 60, 20 };
    static const int judges[3] = { EL_JUDGE_GOOD, EL_JUDGE_GREAT, EL_JUDGE_PGREAT };
    int center = EL_GAME_RESULT_BINS / 2;
    float half = (float)(center * EL_GAME_RESULT_BIN_MS);
    float cx = r.x + r.width / 2;
    float bar = r.width / EL_GAME_RESULT_BINS;
    int peak = 1;

    DrawRectangleRec(r, (Color){ 0, 0, 0, 110 });

    for (int i = 0; i < 3; i++)
    {
        float w = windows[i] / half * r.width / 2;

        DrawRectangleRec((Rectangle){ cx - w, r.y, w * 2, r.height }, Fade(judge_color(judges[i]), 0.07f));
    }

    for (int i = 0; i < EL_GAME_RESULT_BINS; i++)
    {
        peak = st->hist[i] > peak ? st->hist[i] : peak;
    }

    for (int i = 0; i < EL_GAME_RESULT_BINS; i++)
    {
        float h = (r.height - 12) * st->hist[i] / peak;
        float ms = (float)((i - center) * EL_GAME_RESULT_BIN_MS);

        if (st->hist[i])
        {
            DrawRectangleRec((Rectangle){ r.x + i * bar + 1, r.y + r.height - h, bar - 2, h }, ms_color(ms));
        }
    }

    DrawRectangle((int)cx, (int)r.y, 1, (int)r.height, Fade(WHITE, 0.5f));

    if (st->hits)
    {
        float mx = cx + st->mean_ms / half * r.width / 2;

        DrawRectangle((int)mx - 1, (int)r.y, 2, (int)r.height, RAYWHITE);
    }

    label(TextFormat("-%d ms  FAST", (int)half), (int)r.x, (int)(r.y + r.height + 6));
    label("0", (int)cx - 4, (int)(r.y + r.height + 6));
    label(TextFormat("SLOW  +%d ms", (int)half), (int)(r.x + r.width - el_game_gui_text_width(TextFormat("SLOW  +%d ms", (int)half), 16)),
          (int)(r.y + r.height + 6));
}

static void timeline_draw(const struct el_game_result_stats *st, Rectangle r, int gauge_type)
{
    unsigned char rgb[3];
    float step = r.width / EL_GAME_RESULT_TIMELINE;
    float border_y = r.y + r.height * (1 - (float)st->border / 100);

    el_game_judge_gauge_color(gauge_type, 1, rgb);
    DrawRectangleRec(r, (Color){ 0, 0, 0, 110 });

    if (st->border > 0)
    {
        DrawRectangle((int)r.x, (int)border_y, (int)r.width, 1, Fade(WHITE, 0.35f));
    }

    for (int i = 0; i + 1 < EL_GAME_RESULT_TIMELINE; i++)
    {
        Vector2 a = { r.x + i * step, r.y + r.height * (1 - st->timeline_gauge[i] / 100) };
        Vector2 b = { r.x + (i + 1) * step, r.y + r.height * (1 - st->timeline_gauge[i + 1] / 100) };

        DrawLineEx(a, b, 2, (Color){ rgb[0], rgb[1], rgb[2], 255 });
    }

    for (int i = 0; i < EL_GAME_RESULT_TIMELINE; i++)
    {
        if (st->timeline_judge[i] >= EL_JUDGE_BAD)
        {
            DrawRectangleRec((Rectangle){ r.x + i * step, r.y + r.height + 4, step > 2 ? step - 1 : 1, 10 }, judge_color(st->timeline_judge[i]));
        }
    }

    label("start", (int)r.x, (int)(r.y + r.height + 18));
    label("end", (int)(r.x + r.width - el_game_gui_text_width("end", 16)), (int)(r.y + r.height + 18));
}

static void panel(float x, float y, float w, float h)
{
    DrawRectangleRounded((Rectangle){ x, y, w, h }, 0.04f, 8, (Color){ 8, 8, 16, 190 });
}

static void details_draw(const struct el_game_result *r)
{
    const struct el_game_result_stats *st = &r->stats;
    int x = 790;
    float pg = r->notes ? 100.0f * r->counts[EL_JUDGE_PGREAT] / r->notes : 0;
    const char *lean = st->mean_ms > 1 ? "late" : st->mean_ms < -1 ? "early" : "on time";
    int total = st->early + st->late;

    panel(60, 112, 680, 280);
    panel(770, 112, 450, 280);
    panel(60, 400, 680, 250);
    panel(770, 400, 450, 250);
    text_center("JUDGEMENT DETAILS", 30, 34, RAYWHITE);
    text_center(r->title, 76, 20, GRAY);

    label("Timing", 80, 124);
    histogram_draw(st, (Rectangle){ 80, 146, 640, 220 });

    label("Average", x, 130);
    el_game_gui_text(TextFormat("%+.1f ms  %s", st->mean_ms, lean), x, 150, 26, ms_color(st->mean_ms));
    label("Spread (standard deviation)", x, 196);
    el_game_gui_text(TextFormat("%.1f ms", st->stddev_ms), x, 216, 26, RAYWHITE);
    label("FAST / SLOW", x, 262);
    el_game_gui_text(TextFormat("%d / %d", st->early, st->late), x, 282, 26, RAYWHITE);

    if (total)
    {
        float w = 360.0f * st->early / total;

        DrawRectangle(x, 318, (int)w, 8, (Color){ 80, 160, 255, 255 });
        DrawRectangle(x + (int)w, 318, 360 - (int)w, 8, (Color){ 255, 80, 80, 255 });
    }

    label("PGREAT rate", x, 340);
    el_game_gui_text(TextFormat("%.1f %%", pg), x + 120, 336, 22, judge_color(EL_JUDGE_PGREAT));
    label("PGREAT ±20   GREAT ±60   GOOD ±120   BAD ±200 ms", x, 372);

    label("Lanes", 80, 410);

    for (int l = 0; l < EL_GAME_RESULT_LANES; l++)
    {
        int y = 434 + l * 26;
        float ratio = st->lane_notes[l] ? (float)st->lane_pgreat[l] / st->lane_notes[l] : 0;

        el_game_gui_text(l ? TextFormat("KEY %d", l) : "SCRATCH", 80, y, 16, LIGHTGRAY);
        DrawRectangle(170, y + 4, 240, 10, (Color){ 255, 255, 255, 20 });
        DrawRectangle(170, y + 4, (int)(240 * ratio), 10, judge_color(EL_JUDGE_PGREAT));
        el_game_gui_text(TextFormat("%3.0f%%   miss %d   %+.1f ms", ratio * 100, st->lane_miss[l], st->lane_mean_ms[l]), 424, y, 16,
                         st->lane_notes[l] ? LIGHTGRAY : GRAY);
    }

    label("Gauge and misses over the song", x, 410);
    timeline_draw(st, (Rectangle){ (float)x, 434, 410, 150 }, r->gauge_type);

    text_center("ENTER continue     LEFT result", 680, 18, GRAY);
}

int el_game_result_frame(const struct el_game_result *result)
{
    static const struct el_game_result *shown;
    static int page;
    int enter = IsKeyPressed(KEY_ENTER);
    int state;

    if (shown != result)
    {
        shown = result;
        page = 0;
    }

    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_TAB))
    {
        page = !page;
    }

    state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    if (page)
    {
        details_draw(result);
    }
    else
    {
        result_draw(result);
    }

    el_game_gui_end();

    return enter ? EL_GAME_GUI_BACK : state;
}
