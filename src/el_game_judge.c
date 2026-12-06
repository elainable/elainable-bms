// made by Claude

#include "el_game_judge.h"
#include "el_lib_async.h"
#include "el_bms.h"
#include <stdlib.h>
#include <string.h>

#define PRESS_MAX 256
#define GAUGE_MIN 2.0
#define GAUGE_MAX 100.0
#define GAUGE_BAD 2.0
#define GAUGE_POOR 6.0
#define LANES 8

struct press {
    int     lane;
    int     pressed;
    int64_t frame;
};

static const int window_ms[EL_JUDGE_COUNT] = { 0, 20, 60, 120, 200, 0 };
static const char *names[EL_JUDGE_COUNT] = { "", "PGREAT", "GREAT", "GOOD", "BAD", "POOR" };

static const struct el_bms *chart;
static unsigned char *state;
static int64_t window[EL_JUDGE_COUNT];
static size_t first;
static struct el_game_judge_score score;
static double gauge_gain;
static long hold[LANES];

static struct el_lib_async_mutex lock = EL_LIB_ASYNC_MUTEX_INIT;
static struct press presses[PRESS_MAX];
static int press_count;

static void gauge_add(double delta)
{
    score.gauge += delta;
    score.gauge = score.gauge < GAUGE_MIN ? GAUGE_MIN : score.gauge > GAUGE_MAX ? GAUGE_MAX : score.gauge;
}

static void gauge_judge(int judge)
{
    switch (judge)
    {
    case EL_JUDGE_PGREAT:
    case EL_JUDGE_GREAT:
        gauge_add(gauge_gain);
        break;
    case EL_JUDGE_GOOD:
        gauge_add(gauge_gain / 2);
        break;
    case EL_JUDGE_BAD:
        gauge_add(-GAUGE_BAD);
        break;
    case EL_JUDGE_POOR:
        gauge_add(-GAUGE_POOR);
        break;
    }
}

static void judge_set(size_t i, int judge, int64_t diff, int64_t frame)
{
    state[i] = (unsigned char)judge;
    score.counts[judge]++;
    score.last = judge;
    score.last_diff = diff;
    score.last_frame = frame;
    gauge_judge(judge);

    if (judge > EL_JUDGE_PGREAT && judge < EL_JUDGE_POOR)
    {
        score.fast += diff < 0;
        score.slow += diff > 0;
    }

    if (judge <= EL_JUDGE_GOOD)
    {
        score.combo++;
        score.max_combo = score.combo > score.max_combo ? score.combo : score.max_combo;
    }
    else
    {
        score.combo = 0;
    }
}

static void judge_drop(size_t i, int64_t frame)
{
    score.counts[state[i]]--;
    state[i] = EL_JUDGE_POOR;
    score.counts[EL_JUDGE_POOR]++;
    score.combo = 0;
    score.last = EL_JUDGE_POOR;
    score.last_frame = frame;
    gauge_add(-GAUGE_POOR);
}

static void release_judge(int lane, int64_t frame)
{
    if (lane >= LANES || hold[lane] < 0)
    {
        return;
    }

    size_t i = (size_t)hold[lane];

    hold[lane] = -1;

    if (frame < chart->notes.ptr[i].end - window[EL_JUDGE_GOOD])
    {
        judge_drop(i, frame);
    }
}

static void press_judge(int lane, int64_t frame)
{
    int64_t bad = window[EL_JUDGE_BAD];
    size_t best = 0;
    int64_t best_diff = 0;
    int found = 0;

    for (size_t i = first; i < chart->notes.len; i++)
    {
        const struct el_bms_note *n = &chart->notes.ptr[i];
        int64_t diff = frame - n->frame;

        if (n->frame > frame + bad)
        {
            break;
        }

        if (state[i] || n->lane != lane || llabs(diff) > bad)
        {
            continue;
        }

        if (!found || llabs(diff) < llabs(best_diff))
        {
            best = i;
            best_diff = diff;
            found = 1;
        }
    }

    if (!found)
    {
        return;
    }

    int judge = EL_JUDGE_PGREAT;
    while (judge < EL_JUDGE_BAD && llabs(best_diff) > window[judge])
    {
        judge++;
    }

    judge_set(best, judge, best_diff, frame);

    if (judge < EL_JUDGE_BAD && lane < LANES && chart->notes.ptr[best].end > chart->notes.ptr[best].frame)
    {
        hold[lane] = (long)best;
    }
}

int el_game_judge_init(const struct el_bms *bms, int rate)
{
    chart = bms;
    state = calloc(bms->notes.len + 1, 1);

    if (!state)
    {
        return 1;
    }

    for (int i = 0; i < EL_JUDGE_COUNT; i++)
    {
        window[i] = (int64_t)window_ms[i] * rate / 1000;
    }

    first = 0;
    press_count = 0;

    for (int i = 0; i < LANES; i++)
    {
        hold[i] = -1;
    }

    memset(&score, 0, sizeof(score));
    score.last_frame = INT64_MIN / 2;
    score.gauge = EL_GAME_JUDGE_GAUGE_START;

    double notes = (double)bms->notes.len;
    gauge_gain = notes > 0 ? 7.605 * notes / (0.01 * notes + 6.5) / notes : 0;

    return 0;
}

void el_game_judge_free(void)
{
    free(state);
    state = NULL;
    chart = NULL;
}

void el_game_judge_key(int lane, int pressed, int64_t frame)
{
    el_lib_async_mutex_lock(&lock);

    if (press_count < PRESS_MAX)
    {
        presses[press_count++] = (struct press){ lane, pressed, frame };
    }

    el_lib_async_mutex_unlock(&lock);
}

void el_game_judge_update(int64_t now)
{
    struct press local[PRESS_MAX];

    el_lib_async_mutex_lock(&lock);
    int count = press_count;
    memcpy(local, presses, count * sizeof(*local));
    press_count = 0;
    el_lib_async_mutex_unlock(&lock);

    for (int i = 0; i < count; i++)
    {
        if (local[i].pressed)
        {
            press_judge(local[i].lane, local[i].frame);
        }
        else
        {
            release_judge(local[i].lane, local[i].frame);
        }
    }

    for (int i = 0; i < LANES; i++)
    {
        if (hold[i] >= 0 && now >= chart->notes.ptr[hold[i]].end)
        {
            hold[i] = -1;
        }
    }

    while (first < chart->notes.len)
    {
        const struct el_bms_note *n = &chart->notes.ptr[first];

        if (!state[first])
        {
            if (n->frame + window[EL_JUDGE_BAD] >= now)
            {
                break;
            }

            judge_set(first, EL_JUDGE_POOR, now - n->frame, now);
        }

        first++;
    }
}

int el_game_judge_note(size_t index)
{
    return state ? state[index] : EL_JUDGE_NONE;
}

int el_game_judge_clear(void)
{
    return score.gauge >= EL_GAME_JUDGE_GAUGE_CLEAR;
}

int el_game_judge_held(size_t index)
{
    for (int i = 0; i < LANES; i++)
    {
        if (hold[i] == (long)index)
        {
            return 1;
        }
    }

    return 0;
}

const char *el_game_judge_name(int judge)
{
    return judge > 0 && judge < EL_JUDGE_COUNT ? names[judge] : "";
}

const struct el_game_judge_score *el_game_judge_score(void)
{
    return &score;
}
