#define _DEFAULT_SOURCE


#include "el_debug.h"
#include "el_input.h"
#include "el_linux.h"
#include "el_audio.h"
#include "el_bms.h"
#include "el_game_gui.h"
#include "el_game_keymap.h"
#include "el_game_play.h"
#include "el_game_select.h"
#include "el_game_sound.h"
#include "el_sound.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define RATE 48000

static volatile sig_atomic_t stop;

static void on_signal(int sig)
{
    (void)sig;
    stop = 1;
}

static void on_key(const struct el_input_data *data, void *user)
{
    (void)user;

    int lane = el_game_keymap_lane(data->code);

    el_game_gui_lane(lane, data->pressed);
    el_game_play_key(lane, data->pressed, data->time_us);
}

static void session_env(void)
{
    char value[96];

    snprintf(value, sizeof(value), "/run/user/%d", (int)getuid());
    setenv("XDG_RUNTIME_DIR", value, 1);

    snprintf(value, sizeof(value), "unix:path=/run/user/%d/bus", (int)getuid());
    setenv("DBUS_SESSION_BUS_ADDRESS", value, 1);
}

static int play_song(const char *file, int offset_ms, int64_t delay)
{
    struct el_bms_header header;
    int state = EL_GAME_GUI_CONTINUE;

    if (el_bms_header_read(file, &header))
    {
        header.title[0] = '\0';
    }

    int failed = el_game_play_load_start(file, RATE);

    while (!failed && !stop && state == EL_GAME_GUI_CONTINUE && !el_game_play_load_done())
    {
        state = el_game_gui_loading(el_game_sound_progress(), header.title);
    }

    failed = failed || el_game_play_load_wait();

    if (failed)
    {
        debug_error("failed load %s", file);
        return state == EL_GAME_GUI_QUIT ? EL_GAME_GUI_QUIT : EL_GAME_GUI_BACK;
    }

    if (!stop && state == EL_GAME_GUI_CONTINUE)
    {
        el_game_play_offset(offset_ms);
        el_game_gui_chart(el_game_play_chart(), RATE);
        el_game_play_start(delay);

        while (!stop && state == EL_GAME_GUI_CONTINUE)
        {
            int64_t now = el_game_play_update();

            state = el_game_gui_frame(now);

            if (el_game_play_finished(now))
            {
                break;
            }
        }

        el_game_gui_chart(NULL, RATE);
    }

    el_game_play_free();

    return stop || state == EL_GAME_GUI_QUIT ? EL_GAME_GUI_QUIT : EL_GAME_GUI_BACK;
}

static void select_loop(const char *dir, int offset_ms, int64_t delay)
{
    char path[512];

    el_game_select_init(dir);

    while (!stop)
    {
        int state = el_game_select_frame(path, sizeof(path));

        if (state == EL_GAME_GUI_QUIT || state == EL_GAME_GUI_BACK)
        {
            break;
        }

        if (state == EL_GAME_SELECT_PLAY && play_song(path, offset_ms, delay) == EL_GAME_GUI_QUIT)
        {
            break;
        }
    }

    el_game_select_free();
}

int main(int argc, char **argv)
{
    printf("ELAINABLE BMS\n");

    const char *file = NULL;
    const char *songs = "tests/assets";
    int alsa_setup = 1;
    int fullscreen = 0;
    int offset_ms = 0;

    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--alsa-setup"))
        {
            alsa_setup = 1;
        }
        else if (!strcmp(argv[i], "--shared"))
        {
            alsa_setup = 0;
        }

        else if (!strcmp(argv[i], "--fullscreen"))
        {
            fullscreen = 1;
        }
        else if (!strncmp(argv[i], "--offset=", 9))
        {
            offset_ms = atoi(argv[i] + 9);
        }
        else if (!strncmp(argv[i], "--songs=", 8))
        {
            songs = argv[i] + 8;
        }
        else if (argv[i][0])
        {
            file = argv[i];
        }
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    el_input_fds fds = {0};
    el_linux_input_keyboard_request(&fds);

    if (el_linux_root_drop())
    {
        debug_error("failed root drop");
        return 1;
    }

    if (!fds.len)
    {
        debug_info("no keyboard opened");
        return 1;
    }

    session_env();

    el_input_event_register(on_key);
    el_input_worker_init(el_linux_input_worker, &fds);

    el_game_gui_init();

    if (fullscreen)
    {
        el_game_gui_fullscreen();
    }

    struct el_sound_chunk chunk = { .rate = RATE, .channels = 2, .period = 128, .periods = 3 };
    int failed = alsa_setup && el_linux_sound_alsa_setup();

    if (failed)
    {
        debug_error("failed alsa setup");
    }
    else if (el_audio_scheduler_init(&chunk) || el_audio_schedule_play())
    {
        debug_error("failed start audio");
        failed = 1;
    }
    else
    {
        debug_info("audio buffer %lu x %u = %.1f ms", chunk.period, chunk.periods, chunk.period * chunk.periods * 1000.0 / chunk.rate);

        int64_t delay = (int64_t)chunk.period * chunk.periods;

        if (file)
        {
            play_song(file, offset_ms, delay);
        }
        else
        {
            select_loop(songs, offset_ms, delay);
        }
    }

    el_game_gui_free();
    el_audio_scheduler_free();
    el_game_sound_cache_free();
    el_linux_sound_alsa_release();
    el_input_worker_free();
    el_linux_input_fds_free(&fds);
    el_lib_vec_free(&fds);

    return failed;
}

