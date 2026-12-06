#define _DEFAULT_SOURCE


#include "el_debug.h"
#include "el_system_input.h"
#include "el_linux.h"
#include "el_system_audio.h"
#include "el_bms.h"
#include "el_game_config.h"
#include "el_game_gui.h"
#include "el_game_input.h"
#include "el_game_judge.h"
#include "el_game_keymap.h"
#include "el_game_play.h"
#include "el_game_result.h"
#include "el_game_record.h"
#include "el_game_select.h"
#include "el_game_settings.h"
#include "el_game_sfx.h"
#include "el_game_bga.h"
#include "el_game_text.h"
#include "el_game_sound.h"
#include "el_system_sound.h"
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

static struct el_game_config config;

static void on_key(const struct el_sys_input_data *data, void *user)
{
    (void)user;

    if (el_game_settings_capture(data->code, data->pressed))
    {
        return;
    }

    int lane = el_game_keymap_lane(data->code);
    int pressed = el_game_keymap_hold(data->code, data->pressed);

    if (lane < 0 || pressed < 0)
    {
        return;
    }

    el_game_gui_lane(lane, pressed);
    el_game_play_key(lane, pressed, data->time_us);
}

static void session_env(void)
{
    char value[96];

    snprintf(value, sizeof(value), "/run/user/%d", (int)getuid());
    setenv("XDG_RUNTIME_DIR", value, 1);

    snprintf(value, sizeof(value), "unix:path=/run/user/%d/bus", (int)getuid());
    setenv("DBUS_SESSION_BUS_ADDRESS", value, 1);
}

static int result_show(const struct el_game_result *result)
{
    int state = EL_GAME_GUI_CONTINUE;

    while (!stop && state == EL_GAME_GUI_CONTINUE)
    {
        state = el_game_result_frame(result);
    }

    return stop || state == EL_GAME_GUI_QUIT ? EL_GAME_GUI_QUIT : EL_GAME_GUI_BACK;
}

static int play_song(const char *file, int offset_ms, int64_t delay)
{
    struct el_bms_header header;
    struct el_game_result result;
    int state = EL_GAME_GUI_CONTINUE;
    int finished = 0;

    if (el_bms_header_read(file, &header))
    {
        header.title[0] = '\0';
        header.artist[0] = '\0';
    }

    el_game_text_utf8(header.title, sizeof(header.title));
    el_game_text_utf8(header.artist, sizeof(header.artist));

    int failed = el_game_play_load_start(file, RATE);

    if (!failed)
    {
        el_game_bga_start(file, RATE);
    }

    while (!failed && !stop && state == EL_GAME_GUI_CONTINUE && !el_game_play_load_done())
    {
        el_game_bga_step();
        state = el_game_gui_loading(el_game_sound_progress(), header.title);
    }

    failed = failed || el_game_play_load_wait();

    if (failed)
    {
        el_game_bga_free();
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

            el_game_bga_step();
            state = el_game_gui_frame(now);

            if (el_game_play_finished(now) || el_game_judge_failed())
            {
                finished = 1;
                break;
            }
        }

        el_game_gui_chart(NULL, RATE);
    }

    if (finished)
    {
        el_game_result_make(&result, header.title, header.artist, (int)el_game_play_chart()->notes.len);
        el_game_result_record(&result, file);
    }

    el_game_play_free();
    el_game_bga_free();

    if (finished && !stop && state == EL_GAME_GUI_CONTINUE)
    {
        return result_show(&result);
    }

    return stop || state == EL_GAME_GUI_QUIT ? EL_GAME_GUI_QUIT : EL_GAME_GUI_BACK;
}

static int settings_show(void)
{
    int state = EL_GAME_GUI_CONTINUE;

    el_game_settings_open(&config);

    while (!stop && state == EL_GAME_GUI_CONTINUE)
    {
        state = el_game_settings_frame();
    }

    return stop || state == EL_GAME_GUI_QUIT ? EL_GAME_GUI_QUIT : EL_GAME_GUI_BACK;
}

static void select_loop(int64_t delay)
{
    char path[512];

    el_game_select_init((const char (*)[512])config.folders, config.folder_count);
    el_game_select_sort_set(config.sort, config.sort_reverse);

    while (!stop)
    {
        int state = el_game_select_frame(path, sizeof(path));

        int sort_mode;
        int sort_reverse;

        el_game_select_sort_get(&sort_mode, &sort_reverse);

        if (config.gauge != el_game_judge_gauge() || config.sort != sort_mode || config.sort_reverse != sort_reverse)
        {
            config.gauge = el_game_judge_gauge();
            config.sort = sort_mode;
            config.sort_reverse = sort_reverse;
            el_game_config_save(&config);
        }

        if (state == EL_GAME_GUI_QUIT || state == EL_GAME_GUI_BACK)
        {
            break;
        }

        if (state == EL_GAME_SELECT_SETTINGS)
        {
            char before[sizeof(config.folders)];
            int before_count = config.folder_count;

            memcpy(before, config.folders, sizeof(before));

            if (settings_show() == EL_GAME_GUI_QUIT)
            {
                break;
            }

            if (before_count != config.folder_count || memcmp(before, config.folders, sizeof(before)))
            {
                el_game_select_free();
                el_game_select_init((const char (*)[512])config.folders, config.folder_count);
    el_game_select_sort_set(config.sort, config.sort_reverse);
            }
        }

        if (state == EL_GAME_SELECT_PLAY && play_song(path, config.offset_ms, delay) == EL_GAME_GUI_QUIT)
        {
            break;
        }
    }

    el_game_select_free();
}

int main(int argc, char **argv)
{
    printf("ELAINABLE BMS\n");

    el_game_config_load(&config);
    el_game_record_load();

    const char *file = NULL;

    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--alsa-setup"))
        {
            config.exclusive = 1;
        }
        else if (!strcmp(argv[i], "--shared"))
        {
            config.exclusive = 0;
        }

        else if (!strcmp(argv[i], "--evdev"))
        {
            config.input = EL_GAME_INPUT_EVDEV;
        }
        else if (!strcmp(argv[i], "--window-input"))
        {
            config.input = EL_GAME_INPUT_WINDOW;
        }
        else if (!strcmp(argv[i], "--fullscreen"))
        {
            config.fullscreen = 1;
        }
        else if (!strncmp(argv[i], "--offset=", 9))
        {
            config.offset_ms = atoi(argv[i] + 9);
        }
        else if (!strncmp(argv[i], "--songs=", 8))
        {
            config.folder_count = 0;
            el_game_config_folder_add(&config, argv[i] + 8);
        }
        else if (argv[i][0])
        {
            file = argv[i];
        }
    }

    el_game_config_apply(&config);

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    el_sys_input_fds fds = {0};
    int input = config.input;

    if (input == EL_GAME_INPUT_EVDEV)
    {
        el_linux_input_keyboard_request(&fds);
    }

    if (el_linux_root_drop())
    {
        debug_error("failed root drop");
        return 1;
    }

    if (input == EL_GAME_INPUT_EVDEV && !fds.len)
    {
        debug_warn("no keyboard opened, using window input");
        input = EL_GAME_INPUT_WINDOW;
    }

    session_env();

    el_game_input_mode_set(input);
    el_sys_input_event_register(on_key);

    if (input == EL_GAME_INPUT_EVDEV)
    {
        el_sys_input_worker_init(el_linux_input_worker, &fds);
    }

    el_game_gui_init();

    if (config.fullscreen)
    {
        el_game_gui_fullscreen();
    }

    struct el_sys_sound_chunk chunk = { .rate = RATE, .channels = 2, .period = 128, .periods = 3 };
    int failed = config.exclusive && el_linux_sound_alsa_setup();

    if (failed)
    {
        debug_error("failed alsa setup");
    }
    else if (el_sys_audio_scheduler_init(&chunk) || el_sys_audio_schedule_play())
    {
        debug_error("failed start audio");
        failed = 1;
    }
    else
    {
        debug_info("audio buffer %lu x %u = %.1f ms", chunk.period, chunk.periods, chunk.period * chunk.periods * 1000.0 / chunk.rate);

        int64_t delay = (int64_t)chunk.period * chunk.periods;

        el_game_sfx_init((int)chunk.rate);

        if (file)
        {
            play_song(file, config.offset_ms, delay);
        }
        else
        {
            select_loop(delay);
        }
    }

    el_game_gui_free();
    el_sys_audio_scheduler_free();
    el_game_sfx_free();
    el_game_sound_cache_free();
    el_game_record_free();
    el_linux_sound_alsa_release();
    el_sys_input_worker_free();
    el_linux_input_fds_free(&fds);
    el_lib_vec_free(&fds);

    return failed;
}

