// made by Claude

#include "el_game_select.h"
#include "el_bms.h"
#include "el_game_gui.h"
#include "el_game_judge.h"
#include "el_game_record.h"
#include "el_game_result.h"
#include "el_game_sfx.h"
#include "el_game_skin.h"
#include "el_game_text.h"
#include "el_lib_async.h"
#include "el_lib_vec.h"
#include <ctype.h>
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
#define CAB_X 32
#define CAB_Y 76
#define CAB_W 520
#define CAB_H 592
#define CAB_PAD 24
#define CAB_WHEEL_X 612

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
static uint64_t *song_hash;
static size_t song_hash_len;
static int hash_budget;

#define SCOPE_FOLDERS -2
#define SCOPE_ALL -1
#define FOLDER_MARK '\x01'

static el_bms_headers library;
static uint64_t *library_hash;
static size_t library_hash_len;
static size_t *view_index;
static int scope = SCOPE_FOLDERS;
static char search[64];

static int scan_done(void);

struct song_pair {
    struct el_bms_header    header;
    uint64_t                hash;
    size_t                  index;
};

struct hash_entry {
    char        path[512];
    uint64_t    hash;
};

static int sort_mode;
static int sort_reverse;
static struct el_lib_async hash_task;
static int hash_running;
static int hash_all;
static struct hash_entry *hash_entries;
static size_t hash_entry_count;

static int record_lamp(uint64_t hash)
{
    const struct el_game_record *r = el_game_record_get(hash);

    return r ? r->lamp : EL_GAME_LAMP_NONE;
}

static long record_rate(uint64_t hash)
{
    const struct el_game_record *r = el_game_record_get(hash);

    return r && r->max_ex > 0 ? (long)r->ex * 100000 / r->max_ex : -1;
}

static int pair_cmp(const void *a, const void *b)
{
    const struct song_pair *x = a;
    const struct song_pair *y = b;
    int c = 0;

    switch (sort_mode)
    {
    case EL_GAME_SORT_LEVEL:
        c = x->header.level - y->header.level;
        break;
    case EL_GAME_SORT_ARTIST:
        c = strcasecmp(x->header.artist, y->header.artist);
        break;
    case EL_GAME_SORT_BPM:
        c = x->header.bpm < y->header.bpm ? -1 : x->header.bpm > y->header.bpm;
        break;
    case EL_GAME_SORT_CLEAR:
        c = record_lamp(x->hash) - record_lamp(y->hash);
        break;
    case EL_GAME_SORT_SCORE:
        c = record_rate(x->hash) < record_rate(y->hash) ? -1 : record_rate(x->hash) > record_rate(y->hash);
        break;
    }

    c = sort_reverse ? -c : c;

    if (!c)
    {
        c = strcasecmp(x->header.title, y->header.title);
    }

    return c ? c : x->header.level - y->header.level;
}

static void songs_sort(void)
{
    char path[sizeof(songs.ptr->path)] = "";
    struct song_pair *pairs;

    if (!songs.len || songs.ptr[0].path[0] == FOLDER_MARK || !(pairs = malloc(songs.len * sizeof(*pairs))))
    {
        return;
    }

    snprintf(path, sizeof(path), "%s", songs.ptr[selected < songs.len ? selected : 0].path);

    for (size_t i = 0; i < songs.len; i++)
    {
        pairs[i].header = songs.ptr[i];
        pairs[i].hash = i < song_hash_len ? song_hash[i] : 0;
        pairs[i].index = view_index ? view_index[i] : 0;
    }

    qsort(pairs, songs.len, sizeof(*pairs), pair_cmp);
    selected = 0;

    for (size_t i = 0; i < songs.len; i++)
    {
        songs.ptr[i] = pairs[i].header;

        if (i < song_hash_len)
        {
            song_hash[i] = pairs[i].hash;
        }

        if (view_index)
        {
            view_index[i] = pairs[i].index;
        }

        if (!strcmp(songs.ptr[i].path, path))
        {
            selected = i;
        }
    }

    free(pairs);
    follow = 1;
}

static int entry_cmp(const void *a, const void *b)
{
    return strcmp(((const struct hash_entry *)a)->path, ((const struct hash_entry *)b)->path);
}

static int hash_run(void *arg)
{
    (void)arg;

    for (size_t i = 0; i < hash_entry_count; i++)
    {
        hash_entries[i].hash = el_game_record_hash(hash_entries[i].path);
    }

    qsort(hash_entries, hash_entry_count, sizeof(*hash_entries), entry_cmp);

    return 0;
}

static void hash_wait(void)
{
    if (hash_running)
    {
        el_lib_async_wait(&hash_task);
        hash_running = 0;
    }

    free(hash_entries);
    hash_entries = NULL;
    hash_entry_count = 0;
}

static void view_build(const char *want);

static void hash_poll(void)
{
    if (hash_running && el_lib_async_done(&hash_task))
    {
        el_lib_async_wait(&hash_task);
        hash_running = 0;

        for (size_t i = 0; i < library.len && i < library_hash_len; i++)
        {
            struct hash_entry key;
            struct hash_entry *found;

            snprintf(key.path, sizeof(key.path), "%s", library.ptr[i].path);
            found = bsearch(&key, hash_entries, hash_entry_count, sizeof(*hash_entries), entry_cmp);

            if (found && !library_hash[i])
            {
                library_hash[i] = found->hash;
            }
        }

        free(hash_entries);
        hash_entries = NULL;
        hash_entry_count = 0;
        hash_all = 1;
        view_build(NULL);

        return;
    }

    if (hash_running || hash_all || !library.len || !scan_done())
    {
        return;
    }

    hash_entries = calloc(library.len, sizeof(*hash_entries));

    if (!hash_entries)
    {
        return;
    }

    hash_entry_count = library.len;

    for (size_t i = 0; i < library.len; i++)
    {
        snprintf(hash_entries[i].path, sizeof(hash_entries[i].path), "%s", library.ptr[i].path);
    }

    hash_running = !el_lib_async_start(&hash_task, hash_run, NULL);

    if (!hash_running)
    {
        free(hash_entries);
        hash_entries = NULL;
        hash_entry_count = 0;
        hash_all = 1;
    }
}

const char *el_game_select_sort_key(int mode)
{
    static const char *keys[EL_GAME_SORT_COUNT] = { "title", "level", "artist", "bpm", "clear", "score" };

    return mode >= 0 && mode < EL_GAME_SORT_COUNT ? keys[mode] : keys[0];
}

static const char *sort_name(void)
{
    static const char *names[EL_GAME_SORT_COUNT] = { "Title", "Level", "Artist", "BPM", "Clear", "Score" };

    return names[sort_mode];
}

void el_game_select_sort_set(int mode, int reverse)
{
    sort_mode = mode >= 0 && mode < EL_GAME_SORT_COUNT ? mode : EL_GAME_SORT_TITLE;
    sort_reverse = reverse != 0;
    songs_sort();
}

void el_game_select_sort_get(int *mode, int *reverse)
{
    *mode = sort_mode;
    *reverse = sort_reverse;
}

static void header_utf8(struct el_bms_header *h)
{
    el_game_text_utf8(h->title, sizeof(h->title));
    el_game_text_utf8(h->artist, sizeof(h->artist));
    el_game_text_utf8(h->genre, sizeof(h->genre));
    el_game_gui_text_prepare(h->title);
    el_game_gui_text_prepare(h->artist);
    el_game_gui_text_prepare(h->genre);
}

static void folder_next(void)
{
    while (folder_next_index < folder_count && el_bms_library_done())
    {
        struct el_bms_header h;

        for (size_t i = 0; !el_bms_library_get(i, &h); i++)
        {
            header_utf8(&h);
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

static int is_folder(size_t i)
{
    return i < songs.len && songs.ptr[i].path[0] == FOLDER_MARK;
}

static int folder_scope(size_t i)
{
    return atoi(songs.ptr[i].path + 1);
}

static int in_root(const char *path, int root)
{
    size_t len = strlen(folders[root]);

    while (len > 1 && folders[root][len - 1] == '/')
    {
        len--;
    }

    return !strncmp(path, folders[root], len) && path[len] == '/';
}

static int text_has(const char *hay, const char *needle)
{
    size_t n = strlen(needle);

    for (; *hay; hay++)
    {
        if (!strncasecmp(hay, needle, n))
        {
            return 1;
        }
    }

    return !n;
}

static int search_match(const struct el_bms_header *h)
{
    return !search[0] || text_has(h->title, search) || text_has(h->artist, search) || text_has(h->genre, search);
}

static const char *root_name(int root)
{
    static char name[512];
    char path[512];
    char *slash;

    snprintf(path, sizeof(path), "%s", folders[root]);

    while (strlen(path) > 1 && path[strlen(path) - 1] == '/')
    {
        path[strlen(path) - 1] = '\0';
    }

    slash = strrchr(path, '/');
    snprintf(name, sizeof(name), "%s", slash && slash[1] ? slash + 1 : path);

    return name;
}

static void folder_counts(int root, int *charts, int *cleared, int lamps[EL_GAME_LAMP_COUNT])
{
    *charts = 0;
    *cleared = 0;
    memset(lamps, 0, sizeof(int) * EL_GAME_LAMP_COUNT);

    for (size_t i = 0; i < library.len; i++)
    {
        const struct el_game_record *r;
        int lamp;

        if (root >= 0 && !in_root(library.ptr[i].path, root))
        {
            continue;
        }

        r = i < library_hash_len ? el_game_record_get(library_hash[i]) : NULL;
        lamp = r ? r->lamp : EL_GAME_LAMP_NONE;
        (*charts)++;
        *cleared += lamp >= EL_GAME_LAMP_ASSIST;
        lamps[lamp]++;
    }
}

static void folder_push(int root)
{
    struct el_bms_header h;
    int lamps[EL_GAME_LAMP_COUNT];
    int charts;
    int cleared;

    folder_counts(root, &charts, &cleared, lamps);
    memset(&h, 0, sizeof(h));
    snprintf(h.path, sizeof(h.path), "%c%d", FOLDER_MARK, root);
    snprintf(h.title, sizeof(h.title), "%s", root < 0 ? "All songs" : root_name(root));
    snprintf(h.artist, sizeof(h.artist), "%d charts", charts);
    snprintf(h.genre, sizeof(h.genre), "%d cleared", cleared);
    h.level = charts;
    el_lib_vec_push(&songs, h);
}

static void view_build(const char *want)
{
    char path[sizeof(songs.ptr->path)] = "";
    size_t cap = library.len + (size_t)folder_count + 2;

    if (want)
    {
        snprintf(path, sizeof(path), "%s", want);
    }
    else if (songs.len && selected < songs.len)
    {
        snprintf(path, sizeof(path), "%s", songs.ptr[selected].path);
    }

    el_lib_vec_clear(&songs);
    free(song_hash);
    free(view_index);
    song_hash = calloc(cap, sizeof(*song_hash));
    view_index = calloc(cap, sizeof(*view_index));
    song_hash_len = song_hash && view_index ? cap : 0;
    selected = 0;

    if (scope >= folder_count)
    {
        scope = SCOPE_ALL;
    }

    if (scope == SCOPE_FOLDERS && !search[0])
    {
        folder_push(SCOPE_ALL);

        for (int r = 0; r < folder_count; r++)
        {
            folder_push(r);
        }
    }
    else
    {
        for (size_t i = 0; i < library.len; i++)
        {
            if ((scope < 0 || in_root(library.ptr[i].path, scope)) && search_match(&library.ptr[i]))
            {
                if (song_hash_len)
                {
                    song_hash[songs.len] = i < library_hash_len ? library_hash[i] : 0;
                    view_index[songs.len] = i;
                }

                el_lib_vec_push(&songs, library.ptr[i]);
            }
        }
    }

    for (size_t i = 0; i < songs.len; i++)
    {
        if (!strcmp(songs.ptr[i].path, path))
        {
            selected = i;
        }
    }

    if (!is_folder(0))
    {
        songs_sort();
    }

    follow = 1;
}

static const struct el_game_record *song_record(size_t i, int force);

static long group_key(size_t i)
{
    const struct el_bms_header *h = &songs.ptr[i];
    const struct el_game_record *r;

    switch (sort_mode)
    {
    case EL_GAME_SORT_LEVEL:
        return h->level;
    case EL_GAME_SORT_ARTIST:
        return toupper((unsigned char)h->artist[0]) < 'A' || toupper((unsigned char)h->artist[0]) > 'Z' ? '#' : toupper((unsigned char)h->artist[0]);
    case EL_GAME_SORT_BPM:
        return (long)(h->bpm / 10);
    case EL_GAME_SORT_CLEAR:
        r = song_record(i, 0);
        return r ? r->lamp : EL_GAME_LAMP_NONE;
    case EL_GAME_SORT_SCORE:
        r = song_record(i, 0);
        return r && r->max_ex > 0 ? (long)r->ex * 9 / r->max_ex : -1;
    }

    return toupper((unsigned char)h->title[0]) < 'A' || toupper((unsigned char)h->title[0]) > 'Z' ? '#' : toupper((unsigned char)h->title[0]);
}

static void jump(int dir)
{
    size_t i = selected;
    long key;

    if (!songs.len || is_folder(0))
    {
        selected = dir > 0 ? (selected + 1 < songs.len ? selected + 1 : selected) : (selected > 0 ? selected - 1 : 0);
        follow = 1;
        return;
    }

    key = group_key(i);

    if (dir > 0)
    {
        while (i + 1 < songs.len && group_key(i + 1) == key)
        {
            i++;
        }

        i = i + 1 < songs.len ? i + 1 : selected;
    }
    else
    {
        while (i > 0 && group_key(i - 1) == key)
        {
            i--;
        }

        if (i == selected && i > 0)
        {
            key = group_key(--i);

            while (i > 0 && group_key(i - 1) == key)
            {
                i--;
            }
        }
    }

    selected = i;
    follow = 1;
}

static void scope_open(int target)
{
    scope = target;
    view_build("");
    sel_anim = 0;
    scroll = 0;
    scroll_anim = 0;
    el_game_sfx_play(EL_GAME_SFX_SETTINGS);
}

static void scope_up(void)
{
    char mark[16];

    snprintf(mark, sizeof(mark), "%c%d", FOLDER_MARK, scope);
    scope = SCOPE_FOLDERS;
    search[0] = '\0';
    view_build(mark);
    sel_anim = (float)selected;
    el_game_sfx_play(EL_GAME_SFX_SETTINGS);
}

static const char *scope_title(void)
{
    if (search[0])
    {
        return "Search";
    }

    return scope == SCOPE_FOLDERS ? "Folders" : scope == SCOPE_ALL ? "All songs" : root_name(scope);
}

static void songs_sync(void)
{
    size_t count;

    folder_next();
    count = el_bms_library_count();

    if (finished.len + count == library.len)
    {
        return;
    }

    el_lib_vec_clear(&library);

    for (size_t i = 0; i < finished.len; i++)
    {
        el_lib_vec_push(&library, finished.ptr[i]);
    }

    for (size_t i = 0; i < count; i++)
    {
        struct el_bms_header h;

        if (!el_bms_library_get(i, &h))
        {
            header_utf8(&h);
            el_lib_vec_push(&library, h);
        }
    }

    free(library_hash);
    library_hash = calloc(library.len ? library.len : 1, sizeof(*library_hash));
    library_hash_len = library_hash ? library.len : 0;
    hash_all = 0;
    view_build(NULL);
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

static const struct el_game_record *song_record(size_t i, int force)
{
    if (i >= song_hash_len || i >= songs.len || is_folder(i))
    {
        return NULL;
    }

    if (!song_hash[i] && (force || hash_budget > 0))
    {
        song_hash[i] = el_game_record_hash(songs.ptr[i].path);
        hash_budget--;

        if (view_index && view_index[i] < library_hash_len)
        {
            library_hash[view_index[i]] = song_hash[i];
        }
    }

    return el_game_record_get(song_hash[i]);
}

static Color lamp_color(int lamp)
{
    unsigned char rgb[3];

    el_game_record_lamp_color(lamp, rgb);

    return (Color){ rgb[0], rgb[1], rgb[2], 255 };
}

static void best_draw(int y)
{
    const struct el_game_record *r = song_record(selected, 1);
    struct el_game_result tmp = { 0 };
    int x = CARD_X + PAD;

    el_game_gui_text("Your best", x, y, 18, GRAY);

    if (!r)
    {
        el_game_gui_text("Not played yet", x, y + 30, 20, LIGHTGRAY);
        return;
    }

    tmp.ex = r->ex;
    tmp.notes = r->max_ex / 2;
    x += chip(x, y + 26, el_game_record_lamp_name(r->lamp), lamp_color(r->lamp)) + 12;
    el_game_gui_text(TextFormat("%s   EX %d   %.1f%%", el_game_result_rank(&tmp), r->ex, r->max_ex ? 100.0 * r->ex / r->max_ex : 0.0),
                     x, y + 32, 20, RAYWHITE);
    el_game_gui_text(TextFormat("Max combo %d   Misses %d   Plays %d", r->max_combo, r->misses, r->plays), CARD_X + PAD, y + 70, 16, LIGHTGRAY);
}

static void gauge_change(int dir)
{
    el_game_judge_gauge_type((el_game_judge_gauge() + dir + EL_GAME_GAUGE_COUNT) % EL_GAME_GAUGE_COUNT);
    el_game_sfx_play(EL_GAME_SFX_GAUGE);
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

static int folder_info(int x, int y, int width, int cab)
{
    const struct el_bms_header *h = &songs.ptr[selected];
    int root = folder_scope(selected);
    int lamps[EL_GAME_LAMP_COUNT];
    int charts;
    int cleared;
    float bx = (float)x;
    int bottom = cab ? CAB_Y + CAB_H - 20 - 40 : CARD_Y + CARD_H - PAD - 54;
    int half = (width - 12) / 2;

    folder_counts(root, &charts, &cleared, lamps);
    DrawRectangle(x, y + 2, 22, 10, (Color){ 230, 190, 90, 255 });
    DrawRectangle(x, y + 8, 44, 30, (Color){ 230, 190, 90, 255 });
    el_game_gui_text(text_fit(h->title, 30, width - 60), x + 58, y + 6, 30, RAYWHITE);
    el_game_gui_text(TextFormat("%d charts   %d cleared", charts, cleared), x, y + 64, 20, LIGHTGRAY);
    el_game_gui_text("Clear lamps", x, y + 112, 16, GRAY);

    for (int l = EL_GAME_LAMP_COUNT - 1; l >= 0 && charts > 0; l--)
    {
        float w = (float)width * lamps[l] / charts;

        if (lamps[l])
        {
            DrawRectangleRec((Rectangle){ bx, (float)y + 136, w, 18 }, lamp_color(l));
            bx += w;
        }
    }

    if (!charts)
    {
        DrawRectangle(x, y + 136, width, 18, Fade(WHITE, 0.06f));
    }

    for (int l = EL_GAME_LAMP_COUNT - 1, row = 0; l >= 0; l--)
    {
        if (lamps[l])
        {
            DrawRectangle(x + (row % 2) * (width / 2), y + 172 + (row / 2) * 24, 12, 12, lamp_color(l));
            el_game_gui_text(TextFormat("%s  %d", el_game_record_lamp_name(l), lamps[l]), x + (row % 2) * (width / 2) + 20,
                             y + 170 + (row / 2) * 24, 15, LIGHTGRAY);
            row++;
        }
    }

    if (button((Rectangle){ (float)x + half + 12, (float)bottom, (float)half, cab ? 40.0f : 54.0f }, "Settings", 20, 0))
    {
        return EL_GAME_SELECT_SETTINGS;
    }

    return button((Rectangle){ (float)x, (float)bottom, (float)half, cab ? 40.0f : 54.0f }, "Open", 24, 1) ? EL_GAME_SELECT_PLAY : 0;
}

static int card_draw(void)
{
    if (is_folder(selected))
    {
        return folder_info(CARD_X + PAD, 140, CARD_W - PAD * 2, 0);
    }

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
    best_draw(GAUGE_Y + 96);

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

    if (search[0])
    {
        el_game_gui_text("No songs match", CARD_X + PAD, 170, 28, RAYWHITE);
        el_game_gui_text(text_fit(TextFormat("\"%s\"", search), 20, CARD_W - PAD * 2), CARD_X + PAD, 214, 20, accent());
        el_game_gui_text("Backspace edits, Esc clears the search.", CARD_X + PAD, 250, 16, LIGHTGRAY);
        return 0;
    }

    if (scope != SCOPE_FOLDERS && library.len)
    {
        el_game_gui_text("This folder is empty", CARD_X + PAD, 170, 28, RAYWHITE);
        el_game_gui_text("Esc or Backspace goes back to the folders.", CARD_X + PAD, 214, 16, LIGHTGRAY);
        return 0;
    }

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

static void sort_change(int reverse)
{
    if (reverse)
    {
        sort_reverse = !sort_reverse;
    }
    else
    {
        sort_mode = (sort_mode + 1) % EL_GAME_SORT_COUNT;
    }

    songs_sort();
    el_game_sfx_play(EL_GAME_SFX_GAUGE);
}

static void sort_chip(int x, int y)
{
    if (scope == SCOPE_FOLDERS && !search[0])
    {
        return;
    }

    int needs = (sort_mode == EL_GAME_SORT_CLEAR || sort_mode == EL_GAME_SORT_SCORE) && !hash_all;
    const char *text = TextFormat("Sort: %s%s%s", sort_name(), sort_reverse ? " (reversed)" : "", needs ? "  reading scores..." : "");
    int w = el_game_gui_text_width(text, 14) + 24;
    Rectangle r = { (float)x, (float)y, (float)w, 26 };
    float h = hot_anim(r, hovering(r));

    surface(r, 13, Fade(WHITE, 0.05f + 0.08f * h), Fade(WHITE, 0.14f + 0.16f * h));
    text_center(text, r, 14, color_mix(LIGHTGRAY, RAYWHITE, h));

    if (click(r))
    {
        sort_change(IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
    }
}

static int list_draw(void)
{
    Rectangle area = { LIST_X, LIST_Y, LIST_W, ROWS * ROW_H };
    int play = 0;
    long first;

    el_game_gui_text(scope_title(), LIST_X + 8, 44, 24, RAYWHITE);
    sort_chip(LIST_X + LIST_W - 300, 44);
    el_game_gui_text(scan_done() ? TextFormat("%zu", songs.len) : TextFormat("%zu  scanning...", songs.len),
                     LIST_X + 20 + el_game_gui_text_width(scope_title(), 24), 50, 16, GRAY);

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

        const struct el_game_record *rec = song_record((size_t)i, 0);

        if (rec)
        {
            DrawRectangleRounded((Rectangle){ LIST_X + 2, y + 9, 4, 28 }, 1.0f, 4, lamp_color(rec->lamp));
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

static int wheel_style(void)
{
    return el_game_skin_get()->select_style == EL_GAME_SKIN_SELECT_WHEEL;
}

static int wheel_draw(void)
{
    const struct el_game_skin *skin = el_game_skin_get();
    float bar_h = (float)skin->bar_height;
    float step = bar_h + 6;
    Rectangle area = { PANEL_X - 30, 0, WIDTH - PANEL_X + 30, HEIGHT };
    long first = (long)sel_anim - (long)(HEIGHT / 2 / step) - 2;
    long last = (long)sel_anim + (long)(HEIGHT / 2 / step) + 2;
    int play = 0;

    el_game_gui_text(scope_title(), PANEL_X + 8, 24, 22, RAYWHITE);
    sort_chip(WIDTH - 330, 22);
    el_game_gui_text(scan_done() ? TextFormat("%zu", songs.len) : TextFormat("%zu  scanning...", songs.len),
                     PANEL_X + 20 + el_game_gui_text_width(scope_title(), 22), 30, 14, GRAY);

    if (!songs.len)
    {
        return 0;
    }

    first = first < 0 ? 0 : first;
    last = last >= (long)songs.len ? (long)songs.len - 1 : last;

    for (int pass = 0; pass < 2; pass++)
    {
        for (long i = first; i <= last; i++)
        {
            const struct el_bms_header *h = &songs.ptr[i];
            const struct el_game_record *rec = song_record((size_t)i, 0);
            float off = i - sel_anim;
            float d = off < 0 ? -off : off;
            float grow = d < 1 ? 1 - d : 0;
            float x = PANEL_X + d * 10 + d * d * 4;
            float y = HEIGHT / 2.0f + off * step - bar_h / 2;
            Rectangle bar = { x - grow * 26, y - grow * 5, WIDTH - x + 60 + grow * 26, bar_h + grow * 10 };
            Color c = difficulty_color(h->difficulty);
            int is_selected = (size_t)i == selected;
            int hot = !is_selected && hovering(bar) && hovering(area);
            float fade = 1 - (d > 6 ? 6 : d) * 0.09f;
            int size = (int)(bar_h * 0.38f + grow * 3);
            const char *diff = difficulty_name(h->difficulty);

            if ((pass == 0) == is_selected || y > HEIGHT || y + bar_h < 0)
            {
                continue;
            }

            if (!el_game_gui_skin_image(is_selected ? EL_GAME_SKIN_FILE_BAR_ACTIVE : EL_GAME_SKIN_FILE_BAR, bar, Fade(WHITE, fade)))
            {
                Color fill = is_selected ? accent_dim(0.38f, 245) : (Color){ 14, 14, 22, (unsigned char)(220 * fade) };

                if (is_selected)
                {
                    DrawRectangleRounded((Rectangle){ bar.x - 6, bar.y - 6, bar.width + 12, bar.height + 12 }, 0.35f, 8, Fade(accent(), 0.25f));
                }

                surface(bar, bar.height / 2 > 12 ? 12 : bar.height / 2, fill, Fade(is_selected ? accent() : WHITE, is_selected ? 0.9f : 0.12f));
            }

            if (hot)
            {
                DrawRectangleRounded(bar, 0.3f, 8, Fade(WHITE, 0.06f));
            }

            DrawRectangleRounded((Rectangle){ bar.x + 8, bar.y + 7, 6, bar.height - 14 }, 1.0f, 4,
                                 rec ? lamp_color(rec->lamp) : Fade(WHITE, 0.08f));
            text_center(TextFormat("%d", h->level), (Rectangle){ bar.x + 20, bar.y, 56, bar.height }, (int)(bar_h * 0.46f),
                        Fade(color_mix(c, RAYWHITE, 0.2f), fade));
            el_game_gui_text(text_fit(h->title, size, (int)(WIDTH - bar.x - 210)), (int)bar.x + 84, (int)(bar.y + (bar.height - size) / 2),
                             size, Fade(is_selected ? RAYWHITE : LIGHTGRAY, fade));

            if (diff[0])
            {
                el_game_gui_text(diff, WIDTH - 24 - el_game_gui_text_width(diff, 14), (int)(bar.y + (bar.height - 14) / 2), 14, Fade(c, fade));
            }

            if (hovering(area) && click(bar))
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
    }

    return play;
}

static int cabinet_style(void)
{
    return el_game_skin_get()->select_style == EL_GAME_SKIN_SELECT_CABINET;
}

static const char *cab_difficulty_label(int difficulty)
{
    static const char *labels[] = { "BEGINNER", "NORMAL", "HYPER", "ANOTHER", "INSANE" };

    return difficulty >= 1 && difficulty <= 5 ? labels[difficulty - 1] : "";
}

static void cab_frame(Rectangle r, Color fill, Color edge)
{
    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, 1, edge);
}

static int cab_button(Rectangle r, const char *label, int primary)
{
    float h = hot_anim(r, hovering(r));
    Color edge = primary ? color_mix(accent(), RAYWHITE, 0.3f * h) : Fade(WHITE, 0.22f + 0.3f * h);

    cab_frame(r, primary ? Fade(accent(), 0.16f + 0.14f * h) : Fade(WHITE, 0.03f + 0.06f * h), edge);
    text_center(label, r, 18, primary ? RAYWHITE : color_mix(LIGHTGRAY, RAYWHITE, h));

    return click(r);
}

static void cab_difficulties(const struct el_bms_header *h, int y)
{
    float w = (CAB_W - CAB_PAD * 2 - 4 * 6) / 5.0f;

    for (int d = 1; d <= 5; d++)
    {
        Rectangle r = { CAB_X + CAB_PAD + (d - 1) * (w + 6), (float)y, w, 62 };
        Color c = difficulty_color(d);
        int on = h->difficulty == d;

        cab_frame(r, on ? Fade(c, 0.20f) : Fade(BLACK, 0.35f), on ? c : Fade(WHITE, 0.10f));

        if (on)
        {
            DrawRectangle((int)r.x, (int)r.y, (int)r.width, 3, c);
        }

        text_center(cab_difficulty_label(d), (Rectangle){ r.x, r.y + 6, r.width, 14 }, 11, on ? color_mix(c, RAYWHITE, 0.4f) : Fade(c, 0.45f));
        text_center(on ? TextFormat("%d", h->level) : "-", (Rectangle){ r.x, r.y + 22, r.width, 36 }, 30, on ? RAYWHITE : Fade(GRAY, 0.5f));
    }
}

static void cab_label(const char *label, int y)
{
    el_game_gui_text(label, CAB_X + CAB_PAD, y + 6, 13, GRAY);
}

static void cab_score(int y)
{
    const struct el_game_record *r = song_record(selected, 1);
    struct el_game_result tmp = { 0 };
    int vx = CAB_X + 190;
    Color lc;

    DrawRectangle(CAB_X + CAB_PAD, y - 14, CAB_W - CAB_PAD * 2, 1, Fade(WHITE, 0.10f));
    cab_label("CLEAR", y);
    cab_label("DJ LEVEL", y + 40);
    cab_label("EX SCORE", y + 82);
    cab_label("MISS COUNT", y + 118);
    cab_label("PLAY COUNT", y + 154);

    if (!r)
    {
        el_game_gui_text("NO PLAY", vx, y + 2, 20, GRAY);

        for (int i = 0; i < 4; i++)
        {
            el_game_gui_text("-", vx, y + (int[]){ 38, 80, 116, 152 }[i], 22, Fade(GRAY, 0.6f));
        }

        return;
    }

    tmp.ex = r->ex;
    tmp.notes = r->max_ex / 2;
    lc = lamp_color(r->lamp);
    DrawRectangle(vx, y + 2, 6, 22, lc);
    el_game_gui_text(el_game_record_lamp_name(r->lamp), vx + 16, y + 2, 20, color_mix(lc, RAYWHITE, 0.3f));
    el_game_gui_text(el_game_result_rank(&tmp), vx, y + 34, 30, (Color){ 255, 215, 90, 255 });
    el_game_gui_text(TextFormat("%d", r->ex), vx, y + 80, 22, RAYWHITE);
    el_game_gui_text(TextFormat("/ %d   %.2f %%", r->max_ex, r->max_ex ? 100.0 * r->ex / r->max_ex : 0.0),
                     vx + el_game_gui_text_width(TextFormat("%d", r->ex), 22) + 10, y + 85, 15, LIGHTGRAY);
    el_game_gui_text(TextFormat("%d", r->misses), vx, y + 116, 22, RAYWHITE);
    el_game_gui_text(TextFormat("%d", r->plays), vx, y + 152, 22, RAYWHITE);
}

static void cab_gauge(int y)
{
    static const char *names[EL_GAME_GAUGE_COUNT] = { "ASSIST EASY", "EASY", "NORMAL", "HARD", "EX-HARD", "HAZARD" };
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
    Rectangle box = { CAB_X + CAB_PAD, (float)y, CAB_W - CAB_PAD * 2, 44 };
    Rectangle left = { box.x + 110, box.y, 44, box.height };
    Rectangle right = { box.x + box.width - 44, box.y, 44, box.height };
    Rectangle mid = { left.x + left.width, box.y, right.x - left.x - left.width, box.height };

    el_game_judge_gauge_color(type, 1, rgb);
    c = (Color){ rgb[0], rgb[1], rgb[2], 255 };

    cab_frame(box, Fade(BLACK, 0.35f), Fade(c, 0.5f));
    DrawRectangle((int)box.x, (int)box.y, 4, (int)box.height, c);
    el_game_gui_text("GAUGE", (int)box.x + 18, (int)box.y + 15, 14, GRAY);
    chevron((int)left.x + 22, (int)box.y + 22, -1, color_mix(GRAY, RAYWHITE, hot_anim(left, hovering(left))));
    chevron((int)right.x + 22, (int)box.y + 22, 1, color_mix(GRAY, RAYWHITE, hot_anim(right, hovering(right))));
    text_center(names[type], mid, 22, c);
    el_game_gui_text(info[type], CAB_X + CAB_PAD, y + 52, 13, Fade(LIGHTGRAY, 0.8f));

    if (click(left))
    {
        gauge_change(-1);
    }

    if (click(right) || click(mid))
    {
        gauge_change(1);
    }
}

static int cab_info(void)
{
    if (is_folder(selected))
    {
        return folder_info(CAB_X + CAB_PAD, CAB_Y + 30, CAB_W - CAB_PAD * 2, 1);
    }

    const struct el_bms_header *h = &songs.ptr[selected];
    int x = CAB_X + CAB_PAD;
    int width = CAB_W - CAB_PAD * 2;
    int size = 32;
    int y = CAB_Y + CAB_H - 20 - 40;
    float half = (width - 10) / 2.0f;

    while (size > 20 && el_game_gui_text_width(h->title, size) > width)
    {
        size -= 2;
    }

    el_game_gui_text(text_fit(h->genre[0] ? h->genre : " ", 16, width), x, CAB_Y + 22, 16, (Color){ 140, 170, 220, 255 });
    el_game_gui_text(text_fit(h->title, size, width), x, CAB_Y + 44 + (32 - size) / 2, size, RAYWHITE);
    el_game_gui_text(text_fit(h->artist, 18, width), x, CAB_Y + 88, 18, LIGHTGRAY);
    cab_difficulties(h, CAB_Y + 126);

    el_game_gui_text("BPM", x, CAB_Y + 212, 13, GRAY);
    el_game_gui_text(TextFormat("%.0f", h->bpm), x + 40, CAB_Y + 204, 24, RAYWHITE);

    if (!h->difficulty)
    {
        el_game_gui_text("LEVEL", x + 180, CAB_Y + 212, 13, GRAY);
        el_game_gui_text(TextFormat("%d", h->level), x + 232, CAB_Y + 204, 24, RAYWHITE);
    }

    cab_score(CAB_Y + 262);
    cab_gauge(CAB_Y + 454);

    if (cab_button((Rectangle){ (float)x + half + 10, (float)y, half, 40 }, "SETTINGS", 0))
    {
        return EL_GAME_SELECT_SETTINGS;
    }

    return cab_button((Rectangle){ (float)x, (float)y, half, 40 }, "START", 1) ? EL_GAME_SELECT_PLAY : 0;
}

static int cab_wheel(void)
{
    const struct el_game_skin *skin = el_game_skin_get();
    float bar_h = (float)skin->bar_height;
    float step = bar_h + 4;
    Rectangle area = { CAB_WHEEL_X - 40, 0, WIDTH - CAB_WHEEL_X + 40, HEIGHT };
    long first = (long)sel_anim - (long)(HEIGHT / 2 / step) - 2;
    long last = (long)sel_anim + (long)(HEIGHT / 2 / step) + 2;
    int play = 0;

    if (!songs.len)
    {
        return 0;
    }

    first = first < 0 ? 0 : first;
    last = last >= (long)songs.len ? (long)songs.len - 1 : last;

    for (int pass = 0; pass < 2; pass++)
    {
        for (long i = first; i <= last; i++)
        {
            const struct el_bms_header *h = &songs.ptr[i];
            const struct el_game_record *rec = song_record((size_t)i, 0);
            float off = i - sel_anim;
            float d = off < 0 ? -off : off;
            float grow = d < 1 ? 1 - d : 0;
            float x = CAB_WHEEL_X + 36 - grow * 36;
            float y = HEIGHT / 2.0f + off * step - bar_h / 2;
            Rectangle bar = { x, y - grow * 4, WIDTH - x + 20, bar_h + grow * 8 };
            Rectangle level = { WIDTH - 108, bar.y + 4, 84, bar.height - 8 };
            Color c = difficulty_color(h->difficulty);
            int is_selected = (size_t)i == selected;
            int hot = !is_selected && hovering(bar) && hovering(area);
            float fade = 1 - (d > 6 ? 6 : d) * 0.08f;
            int size = (int)(bar_h * 0.38f + grow * 2);
            const char *diff = cab_difficulty_label(h->difficulty);

            if ((pass == 0) == is_selected || bar.y > HEIGHT || bar.y + bar.height < 0)
            {
                continue;
            }

            if (!el_game_gui_skin_image(is_selected ? EL_GAME_SKIN_FILE_BAR_ACTIVE : EL_GAME_SKIN_FILE_BAR, bar, Fade(WHITE, fade)))
            {
                cab_frame(bar, is_selected ? (Color){ 52, 54, 66, 245 } : (Color){ 18, 18, 24, (unsigned char)(230 * fade) },
                          is_selected ? (Color){ 255, 215, 110, 255 } : Fade(WHITE, 0.12f));
            }

            if (hot)
            {
                DrawRectangleRec(bar, Fade(WHITE, 0.05f));
            }

            DrawRectangle((int)bar.x + 24, (int)bar.y + 8, 6, (int)bar.height - 16, rec ? lamp_color(rec->lamp) : Fade(WHITE, 0.06f));
            el_game_gui_text(text_fit(h->title, size, (int)(level.x - bar.x - 60)), (int)bar.x + 44, (int)(bar.y + (bar.height - size) / 2), size,
                             Fade(is_selected ? RAYWHITE : LIGHTGRAY, fade));

            if (diff[0])
            {
                text_center(diff, (Rectangle){ level.x, level.y + 2, level.width, 12 }, 10, Fade(c, fade * 0.9f));
            }

            text_center(TextFormat("%d", h->level), (Rectangle){ level.x, level.y + (diff[0] ? 12 : 0), level.width, level.height - (diff[0] ? 12 : 0) },
                        (int)(bar_h * 0.44f), Fade(color_mix(c, RAYWHITE, 0.25f), fade));

            if (hovering(area) && click(bar))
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
    }

    if (songs.len > 1)
    {
        float track = HEIGHT - 180;
        float knob = track / songs.len > 24 ? track / songs.len : 24;
        float top = 90 + (track - knob) * sel_anim / (songs.len - 1);

        DrawRectangle(WIDTH - 6, 90, 3, (int)track, Fade(WHITE, 0.06f));
        DrawRectangle(WIDTH - 6, (int)top, 3, (int)knob, Fade(WHITE, 0.4f));
    }

    return play;
}

static void search_draw(Rectangle r)
{
    const char *text;

    if (!search[0])
    {
        return;
    }

    text = TextFormat("%s%s", search, (int)(GetTime() * 2) % 2 ? "_" : " ");
    surface(r, 19, (Color){ 8, 8, 14, 235 }, Fade(accent(), 0.8f));
    el_game_gui_text("Search", (int)r.x + 16, (int)r.y + 11, 15, GRAY);
    el_game_gui_text(text_fit(text, 20, (int)r.width - 280), (int)r.x + 84, (int)(r.y + (r.height - 20) / 2), 20, RAYWHITE);
    el_game_gui_text(TextFormat("%zu found   Esc clear", songs.len), (int)(r.x + r.width - 170), (int)(r.y + (r.height - 14) / 2), 14, GRAY);
}

static int cab_screen_draw(void)
{
    int action;
    float t = (float)((GetTime() - open_time) / 0.25);
    struct el_game_skin_color p = el_game_skin_get()->panel;
    const char *count = scan_done() ? TextFormat("%s  %zu", scope_title(), songs.len) : TextFormat("%zu  SCANNING...", songs.len);

    el_game_gui_skin_image(EL_GAME_SKIN_FILE_SELECT_BACKGROUND, (Rectangle){ 0, 0, WIDTH, HEIGHT }, WHITE);

    if (!el_game_gui_skin_image(EL_GAME_SKIN_FILE_PANEL, (Rectangle){ CAB_X, CAB_Y, CAB_W, CAB_H }, WHITE))
    {
        cab_frame((Rectangle){ CAB_X, CAB_Y, CAB_W, CAB_H }, (Color){ p.r, p.g, p.b, p.a }, Fade(WHITE, 0.12f));
    }

    el_game_gui_text("MUSIC SELECT", CAB_X, 24, 28, RAYWHITE);
    el_game_gui_text(count, CAB_X + CAB_W - el_game_gui_text_width(count, 14), 36, 14, GRAY);

    action = songs.len ? cab_info() : empty_draw();

    if (cab_wheel())
    {
        action = EL_GAME_SELECT_PLAY;
    }

    if (search[0])
    {
        search_draw((Rectangle){ CAB_X, HEIGHT - 44, CAB_W, 34 });
    }
    else
    {
        el_game_gui_text(scope == SCOPE_FOLDERS ? "UP/DOWN select   ENTER open   type to search   F1 settings   ESC quit"
                                                : "UP/DOWN select   SHIFT+UP/DOWN jump   LEFT/RIGHT gauge   type to search   ESC back",
                         CAB_X, HEIGHT - 32, 14, GRAY);
    }

    el_game_gui_skin_image(EL_GAME_SKIN_FILE_OVERLAY, (Rectangle){ 0, 0, WIDTH, HEIGHT }, WHITE);

    if (t < 1)
    {
        DrawRectangle(0, 0, WIDTH, HEIGHT, Fade(BLACK, (1 - t) * (1 - t) * 0.85f));
    }

    return action;
}

static int screen_draw(void)
{
    if (cabinet_style())
    {
        return cab_screen_draw();
    }

    int action = 0;
    float t = (float)((GetTime() - open_time) / 0.25);

    struct el_game_skin_color p = el_game_skin_get()->panel;
    Color panel = { p.r, p.g, p.b, p.a };

    el_game_gui_skin_image(EL_GAME_SKIN_FILE_SELECT_BACKGROUND, (Rectangle){ 0, 0, WIDTH, HEIGHT }, WHITE);

    if (!el_game_gui_skin_image(EL_GAME_SKIN_FILE_PANEL, (Rectangle){ CARD_X, CARD_Y, CARD_W, CARD_H }, WHITE))
    {
        surface((Rectangle){ CARD_X, CARD_Y, CARD_W, CARD_H }, 18, panel, Fade(WHITE, 0.08f));
    }

    if (!wheel_style())
    {
        surface((Rectangle){ PANEL_X, CARD_Y, PANEL_W, CARD_H }, 18, panel, Fade(WHITE, 0.08f));
    }

    el_game_gui_text("Select music", CARD_X + PAD, 48, 34, RAYWHITE);

    action = songs.len ? card_draw() : empty_draw();

    if (wheel_style() ? wheel_draw() : list_draw())
    {
        action = EL_GAME_SELECT_PLAY;
    }

    if (search[0])
    {
        search_draw(wheel_style() ? (Rectangle){ CARD_X, HEIGHT - 40, CARD_W, 34 } : (Rectangle){ LIST_X, CARD_Y + CARD_H - 46, LIST_W - 16, 34 });
    }
    else
    {
        el_game_gui_text(scope == SCOPE_FOLDERS ? "Up/Down select   Enter open   Type to search   F1 settings   Esc quit"
                                                : "Up/Down select   Shift+Up/Down jump   Left/Right gauge   Tab sort   Type to search   Esc back",
                         wheel_style() ? CARD_X + PAD : LIST_X + 8, wheel_style() ? HEIGHT - 22 : CARD_Y + CARD_H - 34, 14, GRAY);
    }

    el_game_gui_skin_image(EL_GAME_SKIN_FILE_OVERLAY, (Rectangle){ 0, 0, WIDTH, HEIGHT }, WHITE);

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
    hash_wait();
    hash_all = 0;
    selected = 0;
    scroll = 0;
    scroll_anim = 0;
    sel_anim = 0;
    open_time = GetTime();
    el_lib_vec_clear(&finished);
    el_lib_vec_clear(&songs);
    el_lib_vec_clear(&library);
    scope = SCOPE_FOLDERS;
    search[0] = '\0';

    if (folder_count > 0)
    {
        el_bms_library_start(folders[folder_next_index++]);
    }
}

void el_game_select_free(void)
{
    hash_wait();
    el_bms_library_free();
    el_lib_vec_free(&songs);
    el_lib_vec_free(&finished);
    el_lib_vec_free(&library);
    free(song_hash);
    free(library_hash);
    free(view_index);
    song_hash = NULL;
    library_hash = NULL;
    view_index = NULL;
    song_hash_len = 0;
    library_hash_len = 0;
}

int el_game_select_frame(char *out, size_t size)
{
    int action;
    int state;
    float wheel;

    size_t before;

    songs_sync();
    hash_poll();
    before = selected;
    hash_budget = 4;
    mouse = el_game_gui_mouse();
    clicked = 0;

    int shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);

    if (songs.len && (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)))
    {
        if (shift)
        {
            jump(1);
        }
        else
        {
            selected = (selected + 1) % songs.len;
            follow = 1;
        }
    }

    if (songs.len && (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)))
    {
        if (shift)
        {
            jump(-1);
        }
        else
        {
            selected = (selected + songs.len - 1) % songs.len;
            follow = 1;
        }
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
        if ((wheel_style() || cabinet_style()) && songs.len)
        {
            selected = wheel > 0 ? (selected > 0 ? selected - 1 : 0) : (selected + 1 < songs.len ? selected + 1 : selected);
        }
        else
        {
            scroll -= wheel > 0 ? WHEEL_ROWS : -WHEEL_ROWS;
        }
    }

    list_scroll();
    scroll_anim = approach(scroll_anim, (float)scroll, 16);
    sel_anim = approach(sel_anim, (float)selected, 22);

    int enter = songs.len && IsKeyPressed(KEY_ENTER);
    int settings = IsKeyPressed(KEY_F1);

    if (IsKeyPressed(KEY_TAB) && !(scope == SCOPE_FOLDERS && !search[0]))
    {
        sort_change(IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT));
    }

    int typed = 0;

    for (int c; (c = GetCharPressed()) > 0;)
    {
        int n = 0;
        const char *utf8 = CodepointToUTF8(c, &n);

        if (c < 32 || (c == ' ' && !search[0]) || strlen(search) + (size_t)n + 1 > sizeof(search))
        {
            continue;
        }

        strncat(search, utf8, (size_t)n);
        typed = 1;
    }

    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && search[0])
    {
        size_t len = strlen(search);

        while (len > 0 && ((unsigned char)search[len - 1] & 0xC0) == 0x80)
        {
            len--;
        }

        search[len ? len - 1 : 0] = '\0';
        typed = 1;
    }
    else if (IsKeyPressed(KEY_BACKSPACE) && scope != SCOPE_FOLDERS)
    {
        scope_up();
    }

    if (typed)
    {
        view_build(NULL);
    }

    state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    action = screen_draw();
    el_game_gui_end();

    if (selected != before)
    {
        el_game_sfx_play(EL_GAME_SFX_MOVE);
    }

    if (settings || action == EL_GAME_SELECT_SETTINGS)
    {
        el_game_sfx_play(EL_GAME_SFX_SETTINGS);
        return EL_GAME_SELECT_SETTINGS;
    }

    if (state == EL_GAME_GUI_BACK && search[0])
    {
        search[0] = '\0';
        view_build(NULL);
        return EL_GAME_GUI_CONTINUE;
    }

    if (state == EL_GAME_GUI_BACK && scope != SCOPE_FOLDERS)
    {
        scope_up();
        return EL_GAME_GUI_CONTINUE;
    }

    if (songs.len && (enter || action == EL_GAME_SELECT_PLAY) && is_folder(selected))
    {
        scope_open(folder_scope(selected));
        return EL_GAME_GUI_CONTINUE;
    }

    if (songs.len && (enter || action == EL_GAME_SELECT_PLAY))
    {
        el_game_sfx_play(EL_GAME_SFX_START);
        snprintf(out, size, "%s", songs.ptr[selected].path);
        return EL_GAME_SELECT_PLAY;
    }

    return state;
}
