// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_bga.h"
#include "el_game_text.h"
#include "el_bms_parser.h"
#include "el_debug.h"
#include "el_lib_async.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define LAYERS 3
#define LAYER_BASE 0
#define LAYER_TOP 1
#define LAYER_POOR 2
#define IMAGE_MAX_SIDE 4096
#define UPLOADS_PER_STEP 8

struct bga_event {
    int     measure;
    double  pos;
    int     kind;
    int     layer;
    int     id;
    double  value;
    int64_t frame;
};

static struct bga_event *events;
static int event_count;
static int event_cap;
static char *names[EL_BMS_ID_MAX];
static char dir[512];
static unsigned char used[EL_BMS_ID_MAX];
static Image images[EL_BMS_ID_MAX];
static Image keyed[EL_BMS_ID_MAX];
static Texture2D textures[EL_BMS_ID_MAX];
static Texture2D keyed_textures[EL_BMS_ID_MAX];
static int order[EL_BMS_ID_MAX];
static int order_count;
static el_lib_async_atomic decoded_count;
static int upload_next;
static int uploaded;
static struct el_lib_async task;
static int task_running;
static el_lib_async_atomic decoded;
static el_lib_async_atomic cancel;
static int cursor[LAYERS];
static int active;

static void event_add(struct bga_event e)
{
    if (event_count == event_cap)
    {
        int next = event_cap ? event_cap * 2 : 256;
        struct bga_event *grown = realloc(events, (size_t)next * sizeof(*events));

        if (!grown)
        {
            return;
        }

        events = grown;
        event_cap = next;
    }

    events[event_count++] = e;
}

static int event_cmp(const void *a, const void *b)
{
    const struct bga_event *x = a;
    const struct bga_event *y = b;

    if (x->measure != y->measure)
    {
        return x->measure - y->measure;
    }

    if (x->pos != y->pos)
    {
        return x->pos < y->pos ? -1 : 1;
    }

    return x->kind - y->kind;
}

static int frame_cmp(const void *a, const void *b)
{
    const struct bga_event *x = a;
    const struct bga_event *y = b;

    return x->frame < y->frame ? -1 : x->frame > y->frame;
}

static void bga_line(const char *line)
{
    int measure = (line[1] - '0') * 100 + (line[2] - '0') * 10 + (line[3] - '0');
    int channel = (line[4] - '0') * 10 + (line[5] - '0');
    int layer = channel == 4 ? LAYER_BASE : channel == 7 ? LAYER_TOP : channel == 6 ? LAYER_POOR : -1;
    const char *data = line + 7;
    int count = (int)strlen(data) / 2;

    if (layer < 0 || measure < 0 || measure >= EL_BMS_MEASURE_MAX)
    {
        return;
    }

    for (int i = 0; i < count; i++)
    {
        int id = el_bms_id36(data + i * 2);

        if (id > 0 && id < EL_BMS_ID_MAX)
        {
            event_add((struct bga_event){ measure, (double)i / count, EL_BMS_EVENT_NOTE, layer, id, 0, 0 });
            used[id] |= (unsigned char)(1 << layer);
        }
    }
}

static void bmp_header(const char *line)
{
    int id = el_bms_id36(line + 4);

    if (id > 0 && id < EL_BMS_ID_MAX)
    {
        free(names[id]);
        names[id] = strdup(el_bms_header_value(line));
    }
}

static void timing(struct el_bms_parser *p, int rate)
{
    double measure_beat[EL_BMS_MEASURE_MAX];
    double beat = 0;
    double bpm = p->bms->bpm;
    double last_beat = 0;
    double sec = 0;

    for (size_t i = 0; i < p->events.len; i++)
    {
        const struct el_bms_event *e = &p->events.ptr[i];

        if (e->kind != EL_BMS_EVENT_NOTE)
        {
            event_add((struct bga_event){ e->measure, e->pos, e->kind, -1, 0, e->value, 0 });
        }
    }

    for (int m = 0; m < EL_BMS_MEASURE_MAX; m++)
    {
        measure_beat[m] = beat;
        beat += 4 * p->length[m];
    }

    qsort(events, (size_t)event_count, sizeof(*events), event_cmp);

    for (int i = 0; i < event_count; i++)
    {
        struct bga_event *e = &events[i];
        double b = measure_beat[e->measure] + e->pos * 4 * p->length[e->measure];

        sec += (b - last_beat) * 60 / bpm;
        last_beat = b;

        if (e->kind == EL_BMS_EVENT_BPM)
        {
            bpm = e->value > 0 ? e->value : bpm;
        }
        else if (e->kind == EL_BMS_EVENT_STOP)
        {
            sec += e->value / 48 * 60 / bpm;
        }

        e->frame = (int64_t)(sec * rate + 0.5);
    }

    int kept = 0;

    for (int i = 0; i < event_count; i++)
    {
        if (events[i].layer >= 0)
        {
            events[kept++] = events[i];
        }
    }

    event_count = kept;
    qsort(events, (size_t)event_count, sizeof(*events), frame_cmp);
}

static int image_path(char *out, size_t size, const char *name)
{
    static const char *exts[] = { ".png", ".bmp", ".jpg", ".jpeg", ".tga", ".PNG", ".BMP", ".JPG" };
    char base[512];
    char *dot;

    snprintf(out, size, "%s/%s", dir, name);

    if (!access(out, R_OK))
    {
        return 0;
    }

    snprintf(base, sizeof(base), "%s", name);
    dot = strrchr(base, '.');

    if (dot)
    {
        *dot = '\0';
    }

    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); i++)
    {
        snprintf(out, size, "%s/%s%s", dir, base, exts[i]);

        if (!access(out, R_OK))
        {
            return 0;
        }
    }

    char converted[512];

    snprintf(converted, sizeof(converted), "%s", name);
    el_game_text_utf8(converted, sizeof(converted));

    return strcmp(converted, name) ? image_path(out, size, converted) : 1;
}

static int is_video(const char *name)
{
    static const char *videos[] = { ".mpg", ".mpeg", ".mp4", ".wmv", ".avi", ".m1v", ".webm", ".mkv" };
    const char *dot = strrchr(name, '.');

    for (size_t i = 0; dot && i < sizeof(videos) / sizeof(videos[0]); i++)
    {
        if (!strcasecmp(dot, videos[i]))
        {
            return 1;
        }
    }

    return 0;
}

static int decode_run(void *arg)
{
    (void)arg;

    for (int k = 0; k < order_count && !el_lib_async_atomic_get(&cancel); k++)
    {
        int id = order[k];
        char path[1100];
        Image img;

        if (!names[id] || is_video(names[id]) || image_path(path, sizeof(path), names[id]))
        {
            el_lib_async_atomic_set(&decoded_count, k + 1);
            continue;
        }

        img = LoadImage(path);

        if (!img.data || img.width <= 0 || img.height <= 0 || img.width > IMAGE_MAX_SIDE || img.height > IMAGE_MAX_SIDE)
        {
            UnloadImage(img);
            el_lib_async_atomic_set(&decoded_count, k + 1);
            continue;
        }

        ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);

        if (used[id] & (1 << LAYER_TOP))
        {
            unsigned char *px;

            keyed[id] = ImageCopy(img);
            px = keyed[id].data;

            for (int i = 0; px && i < keyed[id].width * keyed[id].height; i++)
            {
                if (px[i * 4] == 0 && px[i * 4 + 1] == 0 && px[i * 4 + 2] == 0)
                {
                    px[i * 4 + 3] = 0;
                }
            }
        }

        images[id] = img;
        el_lib_async_atomic_set(&decoded_count, k + 1);
    }

    el_lib_async_atomic_set(&decoded, 1);

    return 0;
}

int el_game_bga_start(const char *bms_path, int rate)
{
    struct el_bms bms;
    struct el_bms_parser *p;
    char *text;
    char *slash;
    int videos = 0;

    el_game_bga_free();
    text = el_bms_file_read(bms_path);

    if (!text || !(p = calloc(1, sizeof(*p))))
    {
        free(text);
        return 1;
    }

    snprintf(dir, sizeof(dir), "%s", bms_path);
    slash = strrchr(dir, '/');

    if (slash)
    {
        *slash = '\0';
    }
    else
    {
        snprintf(dir, sizeof(dir), ".");
    }

    memset(&bms, 0, sizeof(bms));
    bms.bpm = 130;
    p->bms = &bms;

    for (int m = 0; m < EL_BMS_MEASURE_MAX; m++)
    {
        p->length[m] = 1;
    }

    for (char *cur = text; cur;)
    {
        char *line = el_bms_line_next(&cur);
        int skipping = p->skip;

        if (line[0] != '#')
        {
            continue;
        }

        el_bms_parse_line(p, line);

        if (skipping || p->skip)
        {
            continue;
        }

        if (el_bms_is_channel(line))
        {
            bga_line(line);
        }
        else if (!strncasecmp(line, "#BMP", 4) && el_bms_id36(line + 4) > 0)
        {
            bmp_header(line);
        }
    }

    free(text);
    timing(p, rate);
    el_lib_vec_free(&p->events);
    free(p);
    el_bms_free(&bms);

    for (int id = 1; id < EL_BMS_ID_MAX; id++)
    {
        videos += used[id] && names[id] && is_video(names[id]);
    }

    if (videos)
    {
        debug_info("bga: %d video BGA files are not supported yet, skipped", videos);
    }

    order_count = 0;

    for (int i = 0; i < event_count; i++)
    {
        int id = events[i].id;

        if (!(used[id] & 0x80))
        {
            used[id] |= 0x80;
            order[order_count++] = id;
        }
    }

    el_lib_async_atomic_set(&decoded_count, 0);
    el_lib_async_atomic_set(&decoded, 0);
    el_lib_async_atomic_set(&cancel, 0);
    task_running = event_count > 0 && !el_lib_async_start(&task, decode_run, NULL);

    if (!task_running)
    {
        el_lib_async_atomic_set(&decoded, 1);
    }

    debug_info("bga: %d events", event_count);

    return 0;
}

int el_game_bga_step(void)
{
    int ready = el_lib_async_atomic_get(&decoded_count);
    int done = 0;

    while (upload_next < ready && done < UPLOADS_PER_STEP)
    {
        int id = order[upload_next++];

        if (!images[id].data)
        {
            continue;
        }

        textures[id] = LoadTextureFromImage(images[id]);
        SetTextureFilter(textures[id], TEXTURE_FILTER_BILINEAR);
        UnloadImage(images[id]);
        images[id] = (Image){ 0 };

        if (keyed[id].data)
        {
            keyed_textures[id] = LoadTextureFromImage(keyed[id]);
            SetTextureFilter(keyed_textures[id], TEXTURE_FILTER_BILINEAR);
            UnloadImage(keyed[id]);
            keyed[id] = (Image){ 0 };
        }

        uploaded++;
        done++;
        active = 1;
    }

    if (task_running && el_lib_async_atomic_get(&decoded) && upload_next >= order_count)
    {
        el_lib_async_wait(&task);
        task_running = 0;
    }

    return el_game_bga_ready();
}

int el_game_bga_ready(void)
{
    return el_lib_async_atomic_get(&decoded) && upload_next >= order_count;
}

float el_game_bga_progress(void)
{
    return order_count ? (float)upload_next / (float)order_count : 1;
}

int el_game_bga_active(void)
{
    return active;
}

static int current(int layer, int64_t now)
{
    int id = 0;

    for (int i = cursor[layer]; i < event_count && events[i].frame <= now; i++)
    {
        if (events[i].layer == layer)
        {
            cursor[layer] = i;
        }
    }

    if (cursor[layer] < event_count && events[cursor[layer]].layer == layer && events[cursor[layer]].frame <= now)
    {
        id = events[cursor[layer]].id;
    }

    return id;
}

static void image_draw(Texture2D t, Rectangle area)
{
    float scale;
    float w;
    float h;

    if (!t.id)
    {
        return;
    }

    scale = area.width / t.width < area.height / t.height ? area.width / t.width : area.height / t.height;
    w = t.width * scale;
    h = t.height * scale;
    DrawTexturePro(t, (Rectangle){ 0, 0, (float)t.width, (float)t.height },
                   (Rectangle){ area.x + (area.width - w) / 2, area.y + (area.height - h) / 2, w, h }, (Vector2){ 0, 0 }, 0, WHITE);
}

void el_game_bga_draw(int64_t now, Rectangle area, int poor)
{
    int base;
    int top;
    int miss;

    if (!active)
    {
        return;
    }

    base = current(LAYER_BASE, now);
    top = current(LAYER_TOP, now);
    miss = current(LAYER_POOR, now);

    DrawRectangleRec(area, BLACK);

    if (poor && miss && textures[miss].id)
    {
        image_draw(textures[miss], area);
        return;
    }

    if (base)
    {
        image_draw(textures[base], area);
    }

    if (top)
    {
        image_draw(keyed_textures[top].id ? keyed_textures[top] : textures[top], area);
    }
}

void el_game_bga_free(void)
{
    if (task_running)
    {
        el_lib_async_atomic_set(&cancel, 1);
        el_lib_async_wait(&task);
        task_running = 0;
    }

    for (int id = 0; id < EL_BMS_ID_MAX; id++)
    {
        if (textures[id].id)
        {
            UnloadTexture(textures[id]);
        }

        if (keyed_textures[id].id)
        {
            UnloadTexture(keyed_textures[id]);
        }

        UnloadImage(images[id]);
        UnloadImage(keyed[id]);
        free(names[id]);
        textures[id] = (Texture2D){ 0 };
        keyed_textures[id] = (Texture2D){ 0 };
        images[id] = (Image){ 0 };
        keyed[id] = (Image){ 0 };
        names[id] = NULL;
    }

    free(events);
    events = NULL;
    event_count = 0;
    event_cap = 0;
    memset(used, 0, sizeof(used));
    memset(cursor, 0, sizeof(cursor));
    upload_next = 0;
    order_count = 0;
    el_lib_async_atomic_set(&decoded_count, 0);
    uploaded = 0;
    active = 0;
    el_lib_async_atomic_set(&decoded, 1);
}
