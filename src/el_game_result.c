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
    switch (judge)
    {
    case EL_JUDGE_PGREAT: return SKYBLUE;
    case EL_JUDGE_GREAT: return GOLD;
    case EL_JUDGE_GOOD: return GREEN;
    case EL_JUDGE_BAD: return PURPLE;
    }

    return RED;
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
    DrawText(text, CENTER_X - MeasureText(text, size) / 2, y, size, color);
}

static void result_draw(const struct el_game_result *r)
{
    const char *rank = el_game_result_rank(r);
    int max = r->notes * 2;
    double percent = max ? 100.0 * r->ex / max : 0;

    text_center("RESULT", 40, 40, RAYWHITE);
    text_center(r->title, 100, 28, RAYWHITE);
    text_center(r->artist, 136, 20, GRAY);

    DrawText(rank, LEFT_X, 220, 160, rank_color(rank));
    DrawText(r->clear ? "CLEAR" : "FAILED", LEFT_X + 300, 250, 48, r->clear ? GOLD : RED);
    DrawText(TextFormat("GROOVE %.1f %%", r->gauge), LEFT_X + 300, 310, 24, r->clear ? RED : SKYBLUE);
    DrawText(TextFormat("EX SCORE  %d / %d", r->ex, max), LEFT_X, 420, 26, RAYWHITE);
    DrawText(TextFormat("%.2f %%", percent), LEFT_X, 456, 26, LIGHTGRAY);
    DrawText(TextFormat("MAX COMBO  %d / %d", r->max_combo, r->notes), LEFT_X, 510, 26, RAYWHITE);

    for (int j = EL_JUDGE_PGREAT; j < EL_JUDGE_COUNT; j++)
    {
        int y = 220 + (j - EL_JUDGE_PGREAT) * 44;

        DrawText(el_game_judge_name(j), RIGHT_X, y, 30, judge_color(j));
        DrawText(TextFormat("%5d", r->counts[j]), RIGHT_X + 220, y, 30, RAYWHITE);
    }

    DrawText("FAST", RIGHT_X, 466, 26, (Color){ 80, 160, 255, 255 });
    DrawText(TextFormat("%5d", r->fast), RIGHT_X + 220, 466, 26, RAYWHITE);
    DrawText("SLOW", RIGHT_X, 502, 26, (Color){ 255, 80, 80, 255 });
    DrawText(TextFormat("%5d", r->slow), RIGHT_X + 220, 502, 26, RAYWHITE);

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
