// made by Claude

#include "el_game_judge.h"
#include "el_lib_async.h"
#include "el_bms.h"
#include <stdlib.h>
#include <string.h>

#define PRESS_MAX 256
#define GAUGE_MAX 100.0
#define SURVIVAL_GAIN 0.16
#define RESCUE_BELOW 30.0
#define RESCUE_RATE 0.6
#define LANES 8

struct press {
    int     lane;
    int     pressed;
    int64_t frame;
};

static const int window_ms[EL_JUDGE_COUNT] = { 0, 20, 60, 120, 200, 0 };
static const char *names[EL_JUDGE_COUNT] = { "", "PGREAT", "GREAT", "GOOD", "BAD", "POOR" };

struct gauge_rule {
    const char  *name;
    const char  *key;
    double      start;
    double      min;
    double      border;
    double      good;
    double      bad;
    double      poor;
    int         survival;
    int         rescue;
};

static const struct gauge_rule rules[EL_GAME_GAUGE_COUNT] = {
    { "ASSIST EASY", "assist_easy", 20.0, 2.0, 60.0, 0.5, 1.6, 4.8, 0, 0 },
    { "EASY", "easy", 20.0, 2.0, 80.0, 0.5, 1.6, 4.8, 0, 0 },
    { "GROOVE", "normal", 20.0, 2.0, 80.0, 0.5, 2.0, 6.0, 0, 0 },
    { "HARD", "hard", 100.0, 0.0, 0.0, 0.25, 6.0, 10.0, 1, 1 },
    { "EX-HARD", "ex_hard", 100.0, 0.0, 0.0, 0.0, 12.0, 20.0, 1, 0 },
    { "HAZARD", "hazard", 100.0, 0.0, 0.0, 0.0, GAUGE_MAX, GAUGE_MAX, 1, 0 },
};

static int gauge_type = EL_GAME_GAUGE_NORMAL;
static int hit_judge[LANES];
static int64_t hit_frame[LANES];
static int gauge_failed;
static struct el_game_judge_hit *hits;
static size_t hit_count;
static size_t hit_cap;
static int judge_rate;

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
    const struct gauge_rule *rule = &rules[gauge_type];

    if (gauge_failed)
    {
        return;
    }

    if (delta < 0 && rule->rescue && score.gauge < RESCUE_BELOW)
    {
        delta *= RESCUE_RATE;
    }

    score.gauge += delta;
    score.gauge = score.gauge < rule->min ? rule->min : score.gauge > GAUGE_MAX ? GAUGE_MAX : score.gauge;

    if (rule->survival && score.gauge <= 0)
    {
        score.gauge = 0;
        gauge_failed = 1;
    }
}

static void gauge_judge(int judge)
{
    const struct gauge_rule *rule = &rules[gauge_type];
    double gain = rule->survival ? SURVIVAL_GAIN : gauge_gain;

    switch (judge)
    {
    case EL_JUDGE_PGREAT:
    case EL_JUDGE_GREAT:
        gauge_add(gain);
        break;
    case EL_JUDGE_GOOD:
        gauge_add(gain * rule->good);
        break;
    case EL_JUDGE_BAD:
        gauge_add(-rule->bad);
        break;
    case EL_JUDGE_POOR:
        gauge_add(-rule->poor);
        break;
    }
}

static void hit_log(size_t i, int judge, int64_t diff)
{
    if (hit_count == hit_cap)
    {
        size_t next = hit_cap ? hit_cap * 2 : 1024;
        struct el_game_judge_hit *grown = realloc(hits, next * sizeof(*hits));

        if (!grown)
        {
            return;
        }

        hits = grown;
        hit_cap = next;
    }

    hits[hit_count++] = (struct el_game_judge_hit){
        .frame = chart->notes.ptr[i].frame,
        .diff_ms = judge_rate ? (float)diff * 1000.0f / (float)judge_rate : 0,
        .gauge = (float)score.gauge,
        .judge = (unsigned char)judge,
        .lane = (signed char)chart->notes.ptr[i].lane,
    };
}

static void judge_set(size_t i, int judge, int64_t diff, int64_t frame)
{
    state[i] = (unsigned char)judge;
    score.counts[judge]++;
    score.last = judge;
    score.last_diff = diff;
    score.last_frame = frame;
    gauge_judge(judge);
    hit_log(i, judge, diff);

    if (judge <= EL_JUDGE_GOOD && chart->notes.ptr[i].lane >= 0 && chart->notes.ptr[i].lane < LANES)
    {
        hit_judge[chart->notes.ptr[i].lane] = judge;
        hit_frame[chart->notes.ptr[i].lane] = frame;
    }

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
    gauge_judge(EL_JUDGE_POOR);
    hit_log(i, EL_JUDGE_POOR, 0);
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
    judge_rate = rate;
    hit_count = 0;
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
    score.gauge = rules[gauge_type].start;
    gauge_failed = 0;
    memset(hit_judge, 0, sizeof(hit_judge));

    double notes = (double)bms->notes.len;
    gauge_gain = notes > 0 ? 7.605 * notes / (0.01 * notes + 6.5) / notes : 0;

    return 0;
}

void el_game_judge_free(void)
{
    free(state);
    state = NULL;
    chart = NULL;
    free(hits);
    hits = NULL;
    hit_count = 0;
    hit_cap = 0;
}

const struct el_game_judge_hit *el_game_judge_hits(size_t *count)
{
    *count = hit_count;

    return hits;
}

int64_t el_game_judge_length(void)
{
    int64_t length = 0;

    for (size_t i = 0; chart && i < chart->notes.len; i++)
    {
        length = chart->notes.ptr[i].end > length ? chart->notes.ptr[i].end : length;
    }

    return length;
}

int el_game_judge_rate(void)
{
    return judge_rate;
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
    if (rules[gauge_type].survival)
    {
        return !gauge_failed && score.gauge > 0;
    }

    return score.gauge >= rules[gauge_type].border;
}

int el_game_judge_lane_hit(int lane, int64_t *frame)
{
    if (lane < 0 || lane >= LANES || !hit_judge[lane])
    {
        return EL_JUDGE_NONE;
    }

    *frame = hit_frame[lane];

    return hit_judge[lane];
}

int el_game_judge_failed(void)
{
    return gauge_failed;
}

void el_game_judge_gauge_type(int type)
{
    gauge_type = type >= 0 && type < EL_GAME_GAUGE_COUNT ? type : EL_GAME_GAUGE_NORMAL;
}

int el_game_judge_gauge(void)
{
    return gauge_type;
}

double el_game_judge_gauge_border(void)
{
    return rules[gauge_type].border;
}

int el_game_judge_gauge_survival(int type)
{
    return type >= 0 && type < EL_GAME_GAUGE_COUNT && rules[type].survival;
}

const char *el_game_judge_gauge_name(int type)
{
    return type >= 0 && type < EL_GAME_GAUGE_COUNT ? rules[type].name : "";
}

void el_game_judge_gauge_color(int type, int above, unsigned char rgb[3])
{
    static const unsigned char colors[EL_GAME_GAUGE_COUNT][2][3] = {
        { { 150, 100, 220 }, { 205, 130, 255 } },
        { { 70, 180, 110 }, { 120, 235, 120 } },
        { { 102, 191, 255 }, { 230, 41, 55 } },
        { { 235, 60, 60 }, { 235, 60, 60 } },
        { { 250, 200, 40 }, { 250, 200, 40 } },
        { { 235, 70, 200 }, { 235, 70, 200 } },
    };

    type = type >= 0 && type < EL_GAME_GAUGE_COUNT ? type : EL_GAME_GAUGE_NORMAL;
    memcpy(rgb, colors[type][above ? 1 : 0], 3);
}

const char *el_game_judge_gauge_key(int type)
{
    return type >= 0 && type < EL_GAME_GAUGE_COUNT ? rules[type].key : "";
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
