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

    text_center("ENTER to continue", 660, 20, GRAY);
}

int el_game_result_frame(const struct el_game_result *result)
{
    int enter = IsKeyPressed(KEY_ENTER);
    int state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    result_draw(result);
    el_game_gui_end();

    return enter ? EL_GAME_GUI_BACK : state;
}
