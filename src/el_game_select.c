// made by Claude

#include "el_game_select.h"
#include "el_bms.h"
#include "el_game_gui.h"
#include "el_lib_vec.h"
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define LIST_X 600
#define LIST_W 640
#define LIST_Y 96
#define ROW_H 40
#define ROWS 14
#define INFO_X 40

static el_bms_headers songs;
static size_t selected;
static el_bms_headers finished;
static const char (*folders)[512];
static int folder_count;
static int folder_next_index;

static int song_cmp(const void *a, const void *b)
{
    const struct el_bms_header *x = a;
    const struct el_bms_header *y = b;
    int c = strcasecmp(x->title, y->title);

    return c ? c : x->level - y->level;
}

static void folder_next(void)
{
    while (folder_next_index < folder_count && el_bms_library_done())
    {
        struct el_bms_header h;

        for (size_t i = 0; !el_bms_library_get(i, &h); i++)
        {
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

static void songs_sync(void)
{
    size_t count;
    char path[sizeof(songs.ptr->path)] = "";

    folder_next();
    count = el_bms_library_count();

    if (finished.len + count == songs.len)
    {
        return;
    }

    if (songs.len)
    {
        snprintf(path, sizeof(path), "%s", songs.ptr[selected].path);
    }

    el_lib_vec_clear(&songs);

    for (size_t i = 0; i < finished.len; i++)
    {
        el_lib_vec_push(&songs, finished.ptr[i]);
    }

    for (size_t i = 0; i < count; i++)
    {
        struct el_bms_header h;

        if (!el_bms_library_get(i, &h))
        {
            el_lib_vec_push(&songs, h);
        }
    }

    qsort(songs.ptr, songs.len, sizeof(*songs.ptr), song_cmp);
    selected = 0;

    for (size_t i = 0; i < songs.len; i++)
    {
        if (!strcmp(songs.ptr[i].path, path))
        {
            selected = i;
        }
    }
}

static const char *difficulty_name(int difficulty)
{
    switch (difficulty)
    {
    case 1: return "BEGINNER";
    case 2: return "NORMAL";
    case 3: return "HYPER";
    case 4: return "ANOTHER";
    case 5: return "INSANE";
    }

    return "";
}

static Color difficulty_color(int difficulty)
{
    switch (difficulty)
    {
    case 1: return GREEN;
    case 2: return SKYBLUE;
    case 3: return GOLD;
    case 4: return RED;
    case 5: return PURPLE;
    }

    return GRAY;
}

static void list_draw(void)
{
    long first = (long)selected - ROWS / 2;

    for (int row = 0; row < ROWS; row++)
    {
        long i = first + row;
        int y = LIST_Y + row * ROW_H;

        if (i < 0 || i >= (long)songs.len)
        {
            continue;
        }

        const struct el_bms_header *h = &songs.ptr[i];
        Color c = difficulty_color(h->difficulty);

        if ((size_t)i == selected)
        {
            DrawRectangle(LIST_X, y, LIST_W, ROW_H - 4, (Color){ 40, 60, 90, 255 });
        }

        DrawRectangle(LIST_X, y, 6, ROW_H - 4, c);
        DrawText(TextFormat("%2d", h->level), LIST_X + 16, y + 8, 22, c);
        DrawText(h->title, LIST_X + 64, y + 8, 22, (size_t)i == selected ? RAYWHITE : LIGHTGRAY);
    }
}

static void info_draw(void)
{
    const struct el_bms_header *h = &songs.ptr[selected];
    Color c = difficulty_color(h->difficulty);

    DrawText(h->title, INFO_X, 180, 32, RAYWHITE);
    DrawText(h->artist, INFO_X, 224, 22, LIGHTGRAY);
    DrawText(h->genre, INFO_X, 254, 20, GRAY);

    DrawText(TextFormat("BPM %.0f", h->bpm), INFO_X, 320, 24, RAYWHITE);
    DrawText(TextFormat("LEVEL %d", h->level), INFO_X, 356, 24, c);
    DrawText(difficulty_name(h->difficulty), INFO_X, 392, 24, c);
}

static void screen_draw(void)
{
    DrawText("SELECT MUSIC", INFO_X, 32, 40, RAYWHITE);

    const char *status = scan_done()
        ? TextFormat("%zu charts", songs.len)
        : TextFormat("scanning... %zu charts", songs.len);

    DrawText(status, INFO_X, 84, 20, GRAY);

    if (songs.len)
    {
        list_draw();
        info_draw();
    }
    else if (scan_done())
    {
        DrawText("no charts in the music folders (F1 > MUSIC FOLDERS)", INFO_X, 180, 24, RED);
    }

    DrawText("UP/DOWN select   ENTER play   F1 settings   ESC quit   F11 fullscreen", INFO_X, 680, 18, GRAY);
}

void el_game_select_init(const char (*list)[512], int count)
{
    folders = list;
    folder_count = count;
    folder_next_index = 0;
    selected = 0;
    el_lib_vec_clear(&finished);
    el_lib_vec_clear(&songs);

    if (folder_count > 0)
    {
        el_bms_library_start(folders[folder_next_index++]);
    }
}

void el_game_select_free(void)
{
    el_bms_library_free();
    el_lib_vec_free(&songs);
    el_lib_vec_free(&finished);
}

int el_game_select_frame(char *out, size_t size)
{
    songs_sync();

    if (songs.len && (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)))
    {
        selected = (selected + 1) % songs.len;
    }

    if (songs.len && (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)))
    {
        selected = (selected + songs.len - 1) % songs.len;
    }

    int enter = songs.len && IsKeyPressed(KEY_ENTER);
    int settings = IsKeyPressed(KEY_F1);
    int state = el_game_gui_begin();

    if (state == EL_GAME_GUI_QUIT)
    {
        return state;
    }

    screen_draw();
    el_game_gui_end();

    if (settings)
    {
        return EL_GAME_SELECT_SETTINGS;
    }

    if (enter)
    {
        snprintf(out, size, "%s", songs.ptr[selected].path);
        return EL_GAME_SELECT_PLAY;
    }

    return state;
}
