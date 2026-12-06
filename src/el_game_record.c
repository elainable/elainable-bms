// made by Claude

#define _DEFAULT_SOURCE

#include "el_game_record.h"
#include "el_game_config.h"
#include "el_debug.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HASH_MAX_BYTES (16L * 1024 * 1024)
#define FILE_MAX_LINES 200000

static struct el_game_record *records;
static int record_count;
static int record_cap;

static void records_path(char *out, size_t size)
{
    char dir[480];
    char *slash;

    snprintf(dir, sizeof(dir), "%s", el_game_config_path());
    slash = strrchr(dir, '/');

    if (slash)
    {
        *slash = '\0';
    }

    snprintf(out, size, "%s/scores", dir);
}

static struct el_game_record *record_find(uint64_t hash)
{
    for (int i = 0; i < record_count; i++)
    {
        if (records[i].hash == hash)
        {
            return &records[i];
        }
    }

    return NULL;
}

static struct el_game_record *record_add(uint64_t hash)
{
    if (record_count == record_cap)
    {
        int next = record_cap ? record_cap * 2 : 64;
        struct el_game_record *grown = realloc(records, (size_t)next * sizeof(*records));

        if (!grown)
        {
            return NULL;
        }

        records = grown;
        record_cap = next;
    }

    memset(&records[record_count], 0, sizeof(*records));
    records[record_count].hash = hash;

    return &records[record_count++];
}

int el_game_record_load(void)
{
    char path[512];
    char line[256];
    FILE *f;

    el_game_record_free();
    records_path(path, sizeof(path));
    f = fopen(path, "r");

    if (!f)
    {
        return 0;
    }

    for (int lines = 0; lines < FILE_MAX_LINES && fgets(line, sizeof(line), f); lines++)
    {
        struct el_game_record r = { 0 };
        struct el_game_record *slot;

        if (line[0] == '#' || sscanf(line, "%" SCNx64 " %d %d %d %d %d %d", &r.hash, &r.ex, &r.max_ex, &r.lamp,
                                     &r.max_combo, &r.misses, &r.plays) != 7)
        {
            continue;
        }

        if (!r.hash || r.lamp < EL_GAME_LAMP_NONE || r.lamp >= EL_GAME_LAMP_COUNT || r.ex < 0 || r.max_ex < 0)
        {
            continue;
        }

        slot = record_find(r.hash);
        slot = slot ? slot : record_add(r.hash);

        if (slot)
        {
            *slot = r;
        }
    }

    fclose(f);
    debug_info("records: loaded %d", record_count);

    return 0;
}

void el_game_record_free(void)
{
    free(records);
    records = NULL;
    record_count = 0;
    record_cap = 0;
}

static int records_save(void)
{
    char path[512];
    char tmp[540];
    FILE *f;

    records_path(path, sizeof(path));
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    f = fopen(tmp, "w");

    if (!f)
    {
        debug_warn("records: can not write %s", tmp);
        return 1;
    }

    fprintf(f, "# hash ex max_ex lamp max_combo misses plays\n");

    for (int i = 0; i < record_count; i++)
    {
        const struct el_game_record *r = &records[i];

        fprintf(f, "%016" PRIx64 " %d %d %d %d %d %d\n", r->hash, r->ex, r->max_ex, r->lamp, r->max_combo, r->misses, r->plays);
    }

    if (fclose(f) || rename(tmp, path))
    {
        debug_warn("records: can not save %s", path);
        return 1;
    }

    el_game_config_own(path);

    return 0;
}

uint64_t el_game_record_hash(const char *path)
{
    unsigned char buf[65536];
    uint64_t hash = 1469598103934665603ULL;
    long total = 0;
    size_t n;
    FILE *f = fopen(path, "rb");

    if (!f)
    {
        return 0;
    }

    while (total < HASH_MAX_BYTES && (n = fread(buf, 1, sizeof(buf), f)) > 0)
    {
        for (size_t i = 0; i < n; i++)
        {
            hash ^= buf[i];
            hash *= 1099511628211ULL;
        }

        total += (long)n;
    }

    fclose(f);

    return hash ? hash : 1;
}

const struct el_game_record *el_game_record_get(uint64_t hash)
{
    return hash ? record_find(hash) : NULL;
}

int el_game_record_submit(const struct el_game_record *play, struct el_game_record_news *news)
{
    struct el_game_record *best;

    memset(news, 0, sizeof(*news));

    if (!play->hash)
    {
        return 1;
    }

    best = record_find(play->hash);

    if (best)
    {
        news->played_before = 1;
        news->old_ex = best->ex;
        news->old_lamp = best->lamp;
        news->old_misses = best->misses;
    }
    else if (!(best = record_add(play->hash)))
    {
        return 1;
    }

    news->new_ex = !news->played_before ? play->ex > 0 : play->ex > best->ex;
    news->new_lamp = play->lamp > best->lamp;
    news->new_combo = play->max_combo > best->max_combo;
    news->new_misses = !news->played_before || play->misses < best->misses;

    if (news->new_ex || !news->played_before)
    {
        best->ex = play->ex;
    }

    best->max_ex = play->max_ex;
    best->lamp = news->new_lamp ? play->lamp : best->lamp;
    best->max_combo = news->new_combo ? play->max_combo : best->max_combo;
    best->misses = news->new_misses ? play->misses : best->misses;
    best->plays++;

    return records_save();
}

const char *el_game_record_lamp_name(int lamp)
{
    static const char *names[EL_GAME_LAMP_COUNT] = {
        "No play", "Failed", "Assist Clear", "Easy Clear", "Clear", "Hard Clear", "Ex-Hard Clear", "Hazard Clear", "Full Combo",
    };

    return lamp >= 0 && lamp < EL_GAME_LAMP_COUNT ? names[lamp] : names[0];
}

void el_game_record_lamp_color(int lamp, unsigned char rgb[3])
{
    static const unsigned char colors[EL_GAME_LAMP_COUNT][3] = {
        { 70, 70, 80 }, { 170, 45, 60 }, { 205, 130, 255 }, { 120, 235, 120 }, { 102, 191, 255 },
        { 235, 60, 60 }, { 250, 200, 40 }, { 235, 70, 200 }, { 120, 255, 240 },
    };

    memcpy(rgb, colors[lamp >= 0 && lamp < EL_GAME_LAMP_COUNT ? lamp : 0], 3);
}
