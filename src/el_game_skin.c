// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_skin.h"
#include "el_game_config.h"
#include "el_debug.h"
#include <ctype.h>
#include <limits.h>
#include <dirent.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static struct el_game_skin skin;

static const struct el_game_skin builtin = {
    .name = EL_GAME_SKIN_BUILTIN,
    .lanes_x = 80,
    .lanes_align = EL_GAME_SKIN_ALIGN_LEFT,
    .scratch_right = 0,
    .scratch_width = 90,
    .key_width = 60,
    .lane_gap = 0,
    .judge_y = 600,
    .note_height = 12,
    .beam_height = 240,
    .beam_alpha = 128,
    .judge_text_y = 220,
    .judge_size = 36,
    .gauge_y = 70,
    .background_dim = 0,
    .bomb_size = 100,
    .bomb_time = 260,
    .deck_style = EL_GAME_SKIN_DECK_BARS,
    .deck_height = 48,
    .lane_cover = 0,
    .hud_style = EL_GAME_SKIN_HUD_SIMPLE,
    .bga_show = 1,
    .bga_dim = 0,
    .select_style = EL_GAME_SKIN_SELECT_PANELS,
    .bar_height = 52,
    .sound_volume = 70,
    .show_fast_slow = 1,
    .note_tint = 1,
    .background = { 0, 0, 0, 255 },
    .lane = { 20, 20, 24, 255 },
    .lane_line = { 50, 50, 60, 255 },
    .judge_line = { 230, 41, 55, 255 },
    .accent = { 102, 191, 255, 255 },
    .panel = { 10, 10, 16, 200 },
    .judges = {
        { 102, 191, 255, 255 },
        { 255, 203, 0, 255 },
        { 0, 228, 48, 255 },
        { 200, 122, 255, 255 },
        { 230, 41, 55, 255 },
    },
    .fast = { 80, 160, 255, 255 },
    .slow = { 255, 80, 80, 255 },
    .notes = {
        { 200, 60, 60, 255 },
        { 245, 245, 245, 255 },
        { 80, 140, 255, 255 },
        { 245, 245, 245, 255 },
        { 80, 140, 255, 255 },
        { 245, 245, 245, 255 },
        { 80, 140, 255, 255 },
        { 245, 245, 245, 255 },
    },
};

#define INI_MAX_BYTES 65536
#define INI_MAX_LINES 2000
#define IMAGE_MAX_BYTES (32L * 1024 * 1024)
#define FONT_MAX_BYTES (16L * 1024 * 1024)
#define SOUND_MAX_BYTES (8L * 1024 * 1024)
#define IMPORT_MAX_FILES 64
#define IMPORT_MAX_BYTES (128L * 1024 * 1024)

struct field {
    const char  *key;
    size_t      offset;
    int         min;
    int         max;
};

static const struct field int_fields[] = {
    { "scratch.width", offsetof(struct el_game_skin, scratch_width), 20, 200 },
    { "key.width", offsetof(struct el_game_skin, key_width), 20, 150 },
    { "key.blue_width", offsetof(struct el_game_skin, blue_width), 0, 150 },
    { "lanes.gap", offsetof(struct el_game_skin, lane_gap), 0, 40 },
    { "judge.y", offsetof(struct el_game_skin, judge_y), 120, 680 },
    { "note.height", offsetof(struct el_game_skin, note_height), 2, 40 },
    { "beam.height", offsetof(struct el_game_skin, beam_height), 0, 600 },
    { "beam.alpha", offsetof(struct el_game_skin, beam_alpha), 0, 255 },
    { "judge.text_y", offsetof(struct el_game_skin, judge_text_y), 20, 560 },
    { "judge.size", offsetof(struct el_game_skin, judge_size), 12, 96 },
    { "gauge.y", offsetof(struct el_game_skin, gauge_y), 10, 260 },
    { "background.dim", offsetof(struct el_game_skin, background_dim), 0, 255 },
    { "bomb.size", offsetof(struct el_game_skin, bomb_size), 0, 300 },
    { "bomb.time", offsetof(struct el_game_skin, bomb_time), 80, 1000 },
    { "deck.style", offsetof(struct el_game_skin, deck_style), 0, 1 },
    { "deck.height", offsetof(struct el_game_skin, deck_height), 30, 220 },
    { "lane.cover", offsetof(struct el_game_skin, lane_cover), 0, 80 },
    { "hud.style", offsetof(struct el_game_skin, hud_style), 0, 1 },
    { "bga.show", offsetof(struct el_game_skin, bga_show), 0, 1 },
    { "bga.dim", offsetof(struct el_game_skin, bga_dim), 0, 255 },
    { "select.style", offsetof(struct el_game_skin, select_style), 0, 2 },
    { "select.bar_height", offsetof(struct el_game_skin, bar_height), 36, 90 },
    { "sound.volume", offsetof(struct el_game_skin, sound_volume), 0, 100 },
    { "show.fast_slow", offsetof(struct el_game_skin, show_fast_slow), 0, 1 },
    { "note.tint", offsetof(struct el_game_skin, note_tint), 0, 1 },
};

static const struct field color_fields[] = {
    { "color.background", offsetof(struct el_game_skin, background), 0, 0 },
    { "color.lane", offsetof(struct el_game_skin, lane), 0, 0 },
    { "color.lane_line", offsetof(struct el_game_skin, lane_line), 0, 0 },
    { "color.judge_line", offsetof(struct el_game_skin, judge_line), 0, 0 },
    { "color.accent", offsetof(struct el_game_skin, accent), 0, 0 },
    { "color.panel", offsetof(struct el_game_skin, panel), 0, 0 },
    { "color.fast", offsetof(struct el_game_skin, fast), 0, 0 },
    { "color.slow", offsetof(struct el_game_skin, slow), 0, 0 },
};

static const char *judge_keys[EL_GAME_SKIN_JUDGES] = {
    "color.judge.pgreat", "color.judge.great", "color.judge.good", "color.judge.bad", "color.judge.poor",
};

static const char *const file_keys[EL_GAME_SKIN_FILES] = {
    "image.background", "image.note", "image.scratch", "image.ln", "image.lane", "image.judge_line", "image.beam", "image.bomb",
    "image.select_background", "image.bar", "image.bar_active", "image.panel", "image.overlay",
    "sound.move", "sound.gauge", "sound.start", "sound.settings", "font",
    "image.deck", "image.turntable", "image.key_white", "image.key_blue", "image.key_white_down", "image.key_blue_down",
    "image.hud", "image.gauge", "image.digits", "image.judge", "image.cover",
    "image.note_blue", "image.ln_blue", "image.ln_scratch",
};

#define FIELD_COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define FIELD_INT(s, f) ((int *)((char *)(s) + (f)->offset))
#define FIELD_COLOR(s, f) ((struct el_game_skin_color *)((char *)(s) + (f)->offset))

static void skins_root(char *out, size_t size)
{
    char dir[480];
    char *slash;

    snprintf(dir, sizeof(dir), "%s", el_game_config_path());
    slash = strrchr(dir, '/');

    if (slash)
    {
        *slash = '\0';
    }

    snprintf(out, size, "%s/skins", dir);
}

static char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s))
    {
        s++;
    }

    end = s + strlen(s);

    while (end > s && isspace((unsigned char)end[-1]))
    {
        *--end = '\0';
    }

    return s;
}

static void color_parse(struct el_game_skin_color *c, const char *value)
{
    int r = c->r;
    int g = c->g;
    int b = c->b;
    int a = 255;

    if (sscanf(value, "%d %d %d %d", &r, &g, &b, &a) >= 3)
    {
        c->r = (unsigned char)r;
        c->g = (unsigned char)g;
        c->b = (unsigned char)b;
        c->a = (unsigned char)a;
    }
}

static int name_ok(const char *name)
{
    size_t len = strlen(name);

    if (!len || len >= 64)
    {
        return 0;
    }

    for (const char *c = name; *c; c++)
    {
        if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_')
        {
            return 0;
        }
    }

    return 1;
}

static int inside(const char *path, const char *dir)
{
    char real_path[PATH_MAX];
    char real_dir[PATH_MAX];
    size_t len;

    if (!realpath(path, real_path) || !realpath(dir, real_dir))
    {
        return 0;
    }

    len = strlen(real_dir);

    return !strncmp(real_path, real_dir, len) && real_path[len] == '/';
}

static int ext_in(const char *path, const char *const *list)
{
    const char *dot = strrchr(path, '.');

    for (int i = 0; dot && list[i]; i++)
    {
        if (!strcasecmp(dot, list[i]))
        {
            return 1;
        }
    }

    return 0;
}

static const char *const image_exts[] = { ".png", ".jpg", ".jpeg", ".bmp", ".tga", ".qoi", NULL };
static const char *const font_exts[] = { ".ttf", ".otf", NULL };
static const char *const sound_exts[] = { ".wav", ".ogg", ".flac", NULL };

int el_game_skin_file_is_sound(int file)
{
    return file >= EL_GAME_SKIN_FILE_SOUND_MOVE && file <= EL_GAME_SKIN_FILE_SOUND_SETTINGS;
}

static int type_ok(int file, const char *path)
{
    if (el_game_skin_file_is_sound(file))
    {
        return ext_in(path, sound_exts);
    }

    return ext_in(path, file == EL_GAME_SKIN_FILE_FONT ? font_exts : image_exts);
}

static int regular_ok(const char *path, long max)
{
    struct stat st;

    return !stat(path, &st) && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size <= max;
}

static long type_max(int file)
{
    if (el_game_skin_file_is_sound(file))
    {
        return SOUND_MAX_BYTES;
    }

    return file == EL_GAME_SKIN_FILE_FONT ? FONT_MAX_BYTES : IMAGE_MAX_BYTES;
}

static int relative_ok(const char *value)
{
    const char *p = value;

    if (!value[0] || value[0] == '/' || value[0] == '~' || strchr(value, '\\'))
    {
        return 0;
    }

    while (*p)
    {
        const char *slash = strchr(p, '/');
        size_t len = slash ? (size_t)(slash - p) : strlen(p);

        if ((len == 2 && !strncmp(p, "..", 2)) || len == 0)
        {
            return 0;
        }

        p += len + (slash ? 1 : 0);
    }

    return 1;
}

static unsigned be16(const unsigned char *p)
{
    return (unsigned)p[0] << 8 | p[1];
}

static unsigned be32(const unsigned char *p)
{
    return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3];
}

static unsigned le16(const unsigned char *p)
{
    return (unsigned)p[1] << 8 | p[0];
}

static unsigned le32(const unsigned char *p)
{
    return (unsigned)p[3] << 24 | (unsigned)p[2] << 16 | (unsigned)p[1] << 8 | p[0];
}

static int jpeg_size(FILE *f, unsigned *w, unsigned *h)
{
    unsigned char b[8];

    while (fread(b, 1, 4, f) == 4)
    {
        unsigned len;

        if (b[0] != 0xFF)
        {
            return 1;
        }

        len = be16(b + 2);

        if ((b[1] >= 0xC0 && b[1] <= 0xCF) && b[1] != 0xC4 && b[1] != 0xC8 && b[1] != 0xCC)
        {
            if (fread(b, 1, 5, f) != 5)
            {
                return 1;
            }

            *h = be16(b + 1);
            *w = be16(b + 3);
            return 0;
        }

        if (len < 2 || fseek(f, (long)len - 2, SEEK_CUR))
        {
            return 1;
        }
    }

    return 1;
}

int el_game_skin_image_size(const char *path, unsigned *w, unsigned *h)
{
    unsigned char b[32];
    FILE *f = fopen(path, "rb");
    int err = 1;

    if (!f)
    {
        return 1;
    }

    if (fread(b, 1, sizeof(b), f) == sizeof(b))
    {
        if (!memcmp(b, "\x89PNG\r\n\x1a\n", 8))
        {
            *w = be32(b + 16);
            *h = be32(b + 20);
            err = 0;
        }
        else if (!memcmp(b, "qoif", 4))
        {
            *w = be32(b + 4);
            *h = be32(b + 8);
            err = 0;
        }
        else if (b[0] == 'B' && b[1] == 'M')
        {
            *w = le32(b + 18);
            *h = le32(b + 22);
            *h = (int)*h < 0 ? (unsigned)-(int)*h : *h;
            err = 0;
        }
        else if (b[0] == 0xFF && b[1] == 0xD8)
        {
            err = fseek(f, 2, SEEK_SET) || jpeg_size(f, w, h);
        }
        else if (ext_in(path, (const char *const[]){ ".tga", NULL }))
        {
            *w = le16(b + 12);
            *h = le16(b + 14);
            err = 0;
        }
    }

    fclose(f);

    return err;
}

int el_game_skin_file_ok(int file, const char *path)
{
    if (file < 0 || file >= EL_GAME_SKIN_FILES || !path || !path[0] || !skin.dir[0])
    {
        return 0;
    }

    if (!type_ok(file, path) || !inside(path, skin.dir) || !regular_ok(path, type_max(file)))
    {
        return 0;
    }

    if (file != EL_GAME_SKIN_FILE_FONT && !el_game_skin_file_is_sound(file))
    {
        unsigned w = 0;
        unsigned h = 0;

        if (el_game_skin_image_size(path, &w, &h) || !w || !h || w > EL_GAME_SKIN_IMAGE_MAX_SIDE || h > EL_GAME_SKIN_IMAGE_MAX_SIDE)
        {
            return 0;
        }
    }

    return 1;
}

static void path_join(int file, const char *value)
{
    char path[1100];

    if (!relative_ok(value) || !type_ok(file, value))
    {
        debug_warn("skin: %s = %s is not allowed (only files inside the skin folder)", file_keys[file], value);
        return;
    }

    snprintf(path, sizeof(path), "%.590s/%.500s", skin.dir, value);

    if (!el_game_skin_file_ok(file, path))
    {
        debug_warn("skin: %s is missing, too big or outside the skin folder", path);
        return;
    }

    snprintf(skin.files[file], sizeof(skin.files[file]), "%s", path);
}

static void skin_clamp(struct el_game_skin *s)
{
    for (int i = 0; i < FIELD_COUNT(int_fields); i++)
    {
        int *v = FIELD_INT(s, &int_fields[i]);

        *v = *v < int_fields[i].min ? int_fields[i].min : *v > int_fields[i].max ? int_fields[i].max : *v;
    }

    while (el_game_skin_lanes_width(s) > EL_GAME_SKIN_WIDTH && s->lane_gap > 0)
    {
        s->lane_gap--;
    }

    if (s->blue_width > 0 && s->blue_width < 20)
    {
        s->blue_width = 20;
    }

    while (el_game_skin_lanes_width(s) > EL_GAME_SKIN_WIDTH && s->key_width > 20)
    {
        s->key_width--;
        s->blue_width = s->blue_width > 20 ? s->blue_width - 1 : s->blue_width;
    }

    s->lanes_x = s->lanes_x < 0 ? 0 : s->lanes_x;
    s->lanes_x = s->lanes_x > EL_GAME_SKIN_WIDTH - el_game_skin_lanes_width(s) ? EL_GAME_SKIN_WIDTH - el_game_skin_lanes_width(s) : s->lanes_x;
    s->lanes_align = s->lanes_align < EL_GAME_SKIN_ALIGN_CUSTOM || s->lanes_align > EL_GAME_SKIN_ALIGN_RIGHT ? EL_GAME_SKIN_ALIGN_CUSTOM : s->lanes_align;
}

static void skin_set(const char *key, const char *value)
{
    int lane;

    if (!strcmp(key, "lanes.x"))
    {
        skin.lanes_x = atoi(value);
        skin.lanes_align = EL_GAME_SKIN_ALIGN_CUSTOM;
        return;
    }

    if (!strcmp(key, "lanes.align"))
    {
        for (int i = EL_GAME_SKIN_ALIGN_CUSTOM; i <= EL_GAME_SKIN_ALIGN_RIGHT; i++)
        {
            if (!strcasecmp(value, el_game_skin_align_name(i)))
            {
                skin.lanes_align = i;
            }
        }

        return;
    }

    if (!strcmp(key, "scratch.side"))
    {
        skin.scratch_right = !strcmp(value, "right");
        return;
    }

    if (sscanf(key, "color.note.%d", &lane) == 1 && lane >= 0 && lane < EL_GAME_SKIN_LANES)
    {
        color_parse(&skin.notes[lane], value);
        return;
    }

    for (int i = 0; i < FIELD_COUNT(int_fields); i++)
    {
        if (!strcmp(key, int_fields[i].key))
        {
            *FIELD_INT(&skin, &int_fields[i]) = atoi(value);
            return;
        }
    }

    for (int i = 0; i < FIELD_COUNT(color_fields); i++)
    {
        if (!strcmp(key, color_fields[i].key))
        {
            color_parse(FIELD_COLOR(&skin, &color_fields[i]), value);
            return;
        }
    }

    for (int i = 0; i < EL_GAME_SKIN_JUDGES; i++)
    {
        if (!strcmp(key, judge_keys[i]))
        {
            color_parse(&skin.judges[i], value);
            return;
        }
    }

    for (int i = 0; i < EL_GAME_SKIN_FILES; i++)
    {
        if (!strcmp(key, file_keys[i]))
        {
            path_join(i, value);
            return;
        }
    }

    if (strcmp(key, "name"))
    {
        debug_warn("skin: unknown key %s", key);
    }
}

int el_game_skin_lane_width(const struct el_game_skin *s, int lane)
{
    if (!lane)
    {
        return s->scratch_width;
    }

    return lane % 2 || !s->blue_width ? s->key_width : s->blue_width;
}

int el_game_skin_lanes_width(const struct el_game_skin *s)
{
    int total = 0;

    for (int i = 0; i < EL_GAME_SKIN_LANES; i++)
    {
        total += el_game_skin_lane_width(s, i);
    }

    return total + (EL_GAME_SKIN_LANES - 1) * s->lane_gap;
}

int el_game_skin_lane_offset(const struct el_game_skin *s, int lane)
{
    int x = s->scratch_right ? 0 : s->scratch_width + s->lane_gap;

    if (!lane)
    {
        return s->scratch_right ? el_game_skin_lanes_width(s) - s->scratch_width : 0;
    }

    for (int i = 1; i < lane; i++)
    {
        x += el_game_skin_lane_width(s, i) + s->lane_gap;
    }

    return x;
}

const char *el_game_skin_align_name(int align)
{
    static const char *names[] = { "custom", "left", "center", "right" };

    return align >= 0 && align <= EL_GAME_SKIN_ALIGN_RIGHT ? names[align] : names[0];
}

void el_game_skin_align(struct el_game_skin *s)
{
    int total = el_game_skin_lanes_width(s);

    switch (s->lanes_align)
    {
    case EL_GAME_SKIN_ALIGN_LEFT:
        s->lanes_x = EL_GAME_SKIN_MARGIN;
        break;
    case EL_GAME_SKIN_ALIGN_CENTER:
        s->lanes_x = (EL_GAME_SKIN_WIDTH - total) / 2;
        break;
    case EL_GAME_SKIN_ALIGN_RIGHT:
        s->lanes_x = EL_GAME_SKIN_WIDTH - total - EL_GAME_SKIN_MARGIN;
        break;
    }

    if (s->lanes_x < 0)
    {
        s->lanes_x = 0;
    }
}

const struct el_game_skin *el_game_skin_get(void)
{
    if (!skin.name[0])
    {
        skin = builtin;
    }

    return &skin;
}

int el_game_skin_load(const char *name)
{
    char root[512];
    char path[1100];
    char line[1024];
    FILE *f;

    skin = builtin;

    if (!name || !name[0])
    {
        return 0;
    }

    if (!name_ok(name))
    {
        debug_warn("skin: bad skin name %s, using %s", name, EL_GAME_SKIN_BUILTIN);
        return 1;
    }

    skins_root(root, sizeof(root));
    snprintf(skin.name, sizeof(skin.name), "%s", name);
    snprintf(skin.dir, sizeof(skin.dir), "%s/%.63s", root, name);
    snprintf(path, sizeof(path), "%s/skin.ini", skin.dir);

    if (!access(path, F_OK) && (!inside(path, root) || !regular_ok(path, INI_MAX_BYTES)))
    {
        debug_warn("skin: %s is too big, not a regular file or outside the skins folder", path);
        skin = builtin;
        return 1;
    }

    f = fopen(path, "r");

    if (!f)
    {
        if (strcmp(name, EL_GAME_SKIN_BUILTIN))
        {
            debug_warn("skin: %s not found, using %s", path, EL_GAME_SKIN_BUILTIN);
            skin = builtin;
            return 1;
        }

        return 0;
    }

    for (int lines = 0; lines < INI_MAX_LINES && fgets(line, sizeof(line), f); lines++)
    {
        char *s = trim(line);
        char *eq = strchr(s, '=');

        if (!s[0] || s[0] == '#' || !eq)
        {
            continue;
        }

        *eq = '\0';
        skin_set(trim(s), trim(eq + 1));
    }

    fclose(f);
    skin_clamp(&skin);
    el_game_skin_align(&skin);
    debug_info("skin: loaded %s", path);

    return 0;
}

static int name_add(char (**names)[64], int *count, int *cap, const char *name)
{
    if (*count == *cap)
    {
        int next = *cap ? *cap * 2 : 16;
        char (*grown)[64] = realloc(*names, (size_t)next * sizeof(**names));

        if (!grown)
        {
            return 1;
        }

        *names = grown;
        *cap = next;
    }

    snprintf((*names)[(*count)++], 64, "%s", name);

    return 0;
}

static int name_compare(const void *a, const void *b)
{
    return strcasecmp(a, b);
}

int el_game_skin_list(char (**names)[64])
{
    char root[512];
    struct dirent *entry;
    DIR *d;
    int count = 0;
    int cap = 0;

    *names = NULL;

    if (name_add(names, &count, &cap, EL_GAME_SKIN_BUILTIN))
    {
        return 0;
    }

    skins_root(root, sizeof(root));
    d = opendir(root);

    if (!d)
    {
        return count;
    }

    while ((entry = readdir(d)))
    {
        char ini[1024];

        if (entry->d_name[0] == '.' || !strcmp(entry->d_name, EL_GAME_SKIN_BUILTIN) || strlen(entry->d_name) >= 64)
        {
            continue;
        }

        snprintf(ini, sizeof(ini), "%s/%s/skin.ini", root, entry->d_name);

        if (!access(ini, R_OK) && name_add(names, &count, &cap, entry->d_name))
        {
            break;
        }
    }

    closedir(d);

    if (count > 1)
    {
        qsort(*names + 1, (size_t)count - 1, sizeof(**names), name_compare);
    }

    return count;
}

static void color_write(FILE *f, const char *key, struct el_game_skin_color c)
{
    fprintf(f, "%s = %d %d %d %d\n", key, c.r, c.g, c.b, c.a);
}

static const char *path_rel(const struct el_game_skin *s, const char *path)
{
    size_t len = strlen(s->dir);

    if (len && !strncmp(path, s->dir, len) && path[len] == '/')
    {
        return path + len + 1;
    }

    return path;
}

static void skin_write(FILE *f, const struct el_game_skin *s)
{
    fprintf(f, "# elainable-bms skin\n");
    fprintf(f, "# copy this folder to skins/<your name>/ and edit it\n");
    fprintf(f, "# colors are: red green blue [alpha], 0-255\n");
    fprintf(f, "# image and font paths are relative to this folder\n\n");
    fprintf(f, "name = %s\n\n", s->name);
    fprintf(f, "lanes.x = %d\n", s->lanes_x);
    fprintf(f, "lanes.align = %s\n", el_game_skin_align_name(s->lanes_align));
    fprintf(f, "scratch.side = %s\n", s->scratch_right ? "right" : "left");

    for (int i = 0; i < FIELD_COUNT(int_fields); i++)
    {
        fprintf(f, "%s = %d\n", int_fields[i].key, *FIELD_INT(s, &int_fields[i]));
    }

    fprintf(f, "\n");

    for (int i = 0; i < FIELD_COUNT(color_fields); i++)
    {
        color_write(f, color_fields[i].key, *FIELD_COLOR(s, &color_fields[i]));
    }

    for (int i = 0; i < EL_GAME_SKIN_LANES; i++)
    {
        char key[32];

        snprintf(key, sizeof(key), "color.note.%d", i);
        color_write(f, key, s->notes[i]);
    }

    for (int i = 0; i < EL_GAME_SKIN_JUDGES; i++)
    {
        color_write(f, judge_keys[i], s->judges[i]);
    }

    fprintf(f, "\n");

    for (int i = 0; i < EL_GAME_SKIN_FILES; i++)
    {
        if (s->files[i][0])
        {
            fprintf(f, "%s = %s\n", file_keys[i], path_rel(s, s->files[i]));
        }
        else
        {
            fprintf(f, "# %s = \n", file_keys[i]);
        }
    }
}

static int skin_file_write(const struct el_game_skin *s, const char *dir)
{
    char root[512];
    char path[700];
    FILE *f;

    skins_root(root, sizeof(root));
    snprintf(path, sizeof(path), "%s/skin.ini", dir);

    if (!mkdir(root, 0755))
    {
        el_game_config_own(root);
    }

    if (!mkdir(dir, 0755))
    {
        el_game_config_own(dir);
    }

    f = fopen(path, "w");

    if (!f)
    {
        debug_warn("skin: can not write %s", path);
        return 1;
    }

    skin_write(f, s);
    fclose(f);
    el_game_config_own(path);

    return 0;
}

void el_game_skin_template(void)
{
    char root[512];
    char dir[640];
    char path[700];
    struct el_game_skin s = builtin;

    skins_root(root, sizeof(root));
    snprintf(dir, sizeof(dir), "%s/%s", root, EL_GAME_SKIN_BUILTIN);
    snprintf(path, sizeof(path), "%s/skin.ini", dir);

    if (!access(path, F_OK))
    {
        return;
    }

    skin_file_write(&s, dir);
}

struct el_game_skin *el_game_skin_edit(void)
{
    el_game_skin_get();

    return &skin;
}

int el_game_skin_save(void)
{
    char root[512];

    el_game_skin_get();

    if (!skin.dir[0])
    {
        skins_root(root, sizeof(root));
        snprintf(skin.dir, sizeof(skin.dir), "%s/%.63s", root, skin.name);
    }

    return skin_file_write(&skin, skin.dir);
}

static int file_copy(const char *src, const char *dst)
{
    char buf[65536];
    FILE *in = fopen(src, "rb");
    FILE *out = in ? fopen(dst, "wb") : NULL;
    size_t n;

    while (out && (n = fread(buf, 1, sizeof(buf), in)) > 0)
    {
        fwrite(buf, 1, n, out);
    }

    if (in)
    {
        fclose(in);
    }

    if (!out)
    {
        debug_warn("skin: can not copy %s", src);
        return 1;
    }

    fclose(out);
    el_game_config_own(dst);

    return 0;
}

static void file_take(char *path, size_t size, const char *dir)
{
    char dst[1100];
    const char *base = strrchr(path, '/');

    if (!path[0] || !base)
    {
        return;
    }

    snprintf(dst, sizeof(dst), "%s%s", dir, base);

    if (!regular_ok(path, IMAGE_MAX_BYTES) || !(ext_in(path, image_exts) || ext_in(path, font_exts) || ext_in(path, sound_exts)))
    {
        path[0] = '\0';
        return;
    }

    if (!file_copy(path, dst))
    {
        snprintf(path, size, "%s", dst);
    }
}

static void name_clean(char *out, size_t size, const char *path)
{
    const char *base = strrchr(path, '/');
    size_t n = 0;

    base = base ? base + 1 : path;

    for (; *base && n + 1 < size && n < 48; base++)
    {
        out[n++] = isalnum((unsigned char)*base) || *base == '-' || *base == '_' ? *base : '-';
    }

    out[n] = '\0';

    if (!n)
    {
        snprintf(out, size, "skin");
    }
}

int el_game_skin_import(const char *src, char *name_out, size_t size)
{
    char root[512];
    char ini[1100];
    char base[64];
    char name[64];
    char dir[600];
    size_t root_len;
    int copied = 0;
    long total = 0;
    struct dirent *entry;
    DIR *d;

    snprintf(ini, sizeof(ini), "%s/skin.ini", src);

    if (access(ini, R_OK) || !regular_ok(ini, INI_MAX_BYTES))
    {
        return EL_GAME_SKIN_NOT_FOUND;
    }

    skins_root(root, sizeof(root));
    root_len = strlen(root);

    if (!strncmp(src, root, root_len) && src[root_len] == '/' && !strchr(src + root_len + 1, '/'))
    {
        snprintf(name_out, size, "%s", src + root_len + 1);
        return 0;
    }

    name_clean(base, sizeof(base), src);

    for (int n = 1; n < 100; n++)
    {
        if (n == 1)
        {
            snprintf(name, sizeof(name), "%s", base);
        }
        else
        {
            snprintf(name, sizeof(name), "%s-%d", base, n);
        }

        snprintf(dir, sizeof(dir), "%s/%s", root, name);

        if (strcmp(name, EL_GAME_SKIN_BUILTIN) && access(dir, F_OK))
        {
            break;
        }
    }

    if (!mkdir(root, 0755))
    {
        el_game_config_own(root);
    }

    if (mkdir(dir, 0755))
    {
        return EL_GAME_SKIN_WRITE_FAILED;
    }

    el_game_config_own(dir);
    d = opendir(src);

    if (!d)
    {
        return EL_GAME_SKIN_WRITE_FAILED;
    }

    while ((entry = readdir(d)))
    {
        char from[1400];
        char to[1400];
        struct stat st;

        if (entry->d_name[0] == '.')
        {
            continue;
        }

        snprintf(from, sizeof(from), "%s/%s", src, entry->d_name);
        snprintf(to, sizeof(to), "%s/%s", dir, entry->d_name);

        if (lstat(from, &st) || !S_ISREG(st.st_mode))
        {
            continue;
        }

        if (!strcmp(entry->d_name, "skin.ini") ? st.st_size > INI_MAX_BYTES
            : ext_in(entry->d_name, font_exts) ? st.st_size > FONT_MAX_BYTES
            : ext_in(entry->d_name, sound_exts) ? st.st_size > SOUND_MAX_BYTES
            : !ext_in(entry->d_name, image_exts) || st.st_size > IMAGE_MAX_BYTES)
        {
            debug_warn("skin: import skipped %s", from);
            continue;
        }

        if (ext_in(entry->d_name, image_exts))
        {
            unsigned w = 0;
            unsigned h = 0;

            if (el_game_skin_image_size(from, &w, &h) || !w || !h || w > EL_GAME_SKIN_IMAGE_MAX_SIDE || h > EL_GAME_SKIN_IMAGE_MAX_SIDE)
            {
                debug_warn("skin: import skipped %s (not a readable image or too large)", from);
                continue;
            }
        }

        if (copied >= IMPORT_MAX_FILES || total + st.st_size > IMPORT_MAX_BYTES)
        {
            debug_warn("skin: import stopped, the skin has too many or too big files");
            break;
        }

        if (!file_copy(from, to))
        {
            copied++;
            total += st.st_size;
        }
    }

    closedir(d);
    snprintf(name_out, size, "%s", name);
    debug_info("skin: imported %s as %s", src, name);

    return 0;
}

int el_game_skin_save_as(const char *name)
{
    char root[512];
    char dir[600];
    struct el_game_skin copy;

    if (!name[0] || strlen(name) >= sizeof(skin.name))
    {
        return EL_GAME_SKIN_BAD_NAME;
    }

    for (const char *c = name; *c; c++)
    {
        if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_')
        {
            return EL_GAME_SKIN_BAD_NAME;
        }
    }

    skins_root(root, sizeof(root));
    snprintf(dir, sizeof(dir), "%s/%.63s", root, name);

    if (!strcmp(name, EL_GAME_SKIN_BUILTIN) || !access(dir, F_OK))
    {
        return EL_GAME_SKIN_EXISTS;
    }

    copy = *el_game_skin_get();

    snprintf(copy.name, sizeof(copy.name), "%s", name);
    snprintf(copy.dir, sizeof(copy.dir), "%s", dir);

    if (skin_file_write(&copy, dir))
    {
        return EL_GAME_SKIN_WRITE_FAILED;
    }

    for (int i = 0; i < EL_GAME_SKIN_FILES; i++)
    {
        file_take(copy.files[i], sizeof(copy.files[i]), dir);
    }

    if (skin_file_write(&copy, dir))
    {
        return EL_GAME_SKIN_WRITE_FAILED;
    }

    skin = copy;

    return 0;
}

int el_game_skin_take_file(int file, const char *src)
{
    char root[512];
    char dst[1100];
    const char *base;

    if (file < 0 || file >= EL_GAME_SKIN_FILES)
    {
        return 1;
    }

    el_game_skin_get();

    if (!src || !src[0])
    {
        skin.files[file][0] = '\0';
        return 0;
    }

    skins_root(root, sizeof(root));

    if (!skin.dir[0])
    {
        snprintf(skin.dir, sizeof(skin.dir), "%s/%.63s", root, skin.name);
    }

    if (!mkdir(root, 0755))
    {
        el_game_config_own(root);
    }

    if (!mkdir(skin.dir, 0755))
    {
        el_game_config_own(skin.dir);
    }

    unsigned w = 1;
    unsigned h = 1;

    if (file != EL_GAME_SKIN_FILE_FONT && !el_game_skin_file_is_sound(file) && (el_game_skin_image_size(src, &w, &h) || !w || !h ||
                                           w > EL_GAME_SKIN_IMAGE_MAX_SIDE || h > EL_GAME_SKIN_IMAGE_MAX_SIDE))
    {
        debug_warn("skin: %s is not a readable image or is larger than %d px", src, EL_GAME_SKIN_IMAGE_MAX_SIDE);
        return 1;
    }

    if (!type_ok(file, src) || !regular_ok(src, type_max(file)))
    {
        debug_warn("skin: %s is not a usable %s file or is too big", src, file == EL_GAME_SKIN_FILE_FONT ? "font" : "image");
        return 1;
    }

    base = strrchr(src, '/');
    base = base ? base + 1 : src;
    snprintf(dst, sizeof(dst), "%.590s/%.500s", skin.dir, base);

    if (strcmp(src, dst) && file_copy(src, dst))
    {
        return 1;
    }

    snprintf(skin.files[file], sizeof(skin.files[file]), "%s", dst);

    return 0;
}
