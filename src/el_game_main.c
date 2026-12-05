#define _DEFAULT_SOURCE


#include "el_debug.h"
#include "el_input.h"
#include "el_linux.h"
#include "el_audio.h"
#include "el_bms.h"
#include "el_game_gui.h"
#include "el_game_keymap.h"
#include "el_game_play.h"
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

#ifndef EL_TEST
int main(int argc, char **argv)
#else
int game_main(int argc, char **argv)
#endif
{
    printf("ELAINABLE BMS\n");

    const char *file = NULL;
    int alsa_setup = 0;
    int fullscreen = 0;
    int offset_ms = 0;

    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--alsa-setup"))
        {
            alsa_setup = 1;
        }
        else if (!strcmp(argv[i], "--fullscreen"))
        {
            fullscreen = 1;
        }
        else if (!strncmp(argv[i], "--offset=", 9))
        {
            offset_ms = atoi(argv[i] + 9);
        }
        else if (argv[i][0])
        {
            file = argv[i];
        }
    }

    if (!file)
    {
        printf("usage: %s [--alsa-setup] [--fullscreen] [--offset=ms] song.bms\n", argv[0]);
        return 1;
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    el_input_fds fds = {0};
    el_linux_input_keyboard_get(&fds);

    if (el_linux_root_drop())
    {
        debug_error("failed root drop");
        return 1;
    }

    if (!fds.len)
    {
        debug_info("no keyboard opened, run with sudo");
        return 1;
    }

    session_env();

    el_input_event_register(on_key);
    el_input_worker_init(el_linux_input_worker, &fds);

    struct el_bms_header header;
    if (el_bms_header_read(file, &header))
    {
        header.title[0] = '\0';
    }

    el_game_gui_init();

    if (fullscreen)
    {
        el_game_gui_fullscreen();
    }

    int failed = el_game_play_load_start(file, RATE);

    while (!failed && !stop && !el_game_play_load_done())
    {
        if (!el_game_gui_loading(el_game_sound_progress(), header.title))
        {
            stop = 1;
        }
    }

    failed = failed || el_game_play_load_wait();

    if (failed || stop)
    {
        if (!failed)
        {
            el_game_play_free();
        }

        el_game_gui_free();
        el_input_worker_free();
        el_linux_input_fds_free(&fds);
        el_lib_vec_free(&fds);
        return failed;
    }

    el_game_play_offset(offset_ms);

    if (alsa_setup && el_linux_sound_alsa_setup())
    {
        debug_error("failed alsa setup");
        el_game_play_free();
        el_game_gui_free();
        el_input_worker_free();
        el_linux_input_fds_free(&fds);
        el_lib_vec_free(&fds);
        return 1;
    }

    struct el_sound_chunk chunk = { .rate = RATE, .channels = 2, .period = 128, .periods = 3 };
    if (el_audio_scheduler_init(&chunk) || el_audio_schedule_play())
    {
        debug_error("failed start audio");
        el_audio_scheduler_free();
        el_linux_sound_alsa_release();
        el_game_play_free();
        el_game_gui_free();
        el_input_worker_free();
        el_linux_input_fds_free(&fds);
        el_lib_vec_free(&fds);
        return 1;
    }

    el_game_gui_chart(el_game_play_chart(), RATE);
    debug_info("audio buffer %lu x %u = %.1f ms", chunk.period, chunk.periods, chunk.period * chunk.periods * 1000.0 / chunk.rate);
    el_game_play_start((int64_t)chunk.period * chunk.periods);

    while (!stop && el_game_gui_frame(el_game_play_update()))
    {
    }

    el_game_gui_free();
    el_audio_scheduler_free();
    el_linux_sound_alsa_release();
    el_game_play_free();
    el_input_worker_free();
    el_linux_input_fds_free(&fds);
    el_lib_vec_free(&fds);

    return 0;
}

