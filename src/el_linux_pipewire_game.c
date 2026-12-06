#include "el_linux.h"
#include "el_linux_pipewire_node.h"
#include "el_linux_pw.h"

static struct el_sys_audio_ring mix;
static struct el_linux_pipewire_stream game;
static el_lib_async_atomic opened;

void el_linux_pipewire_game_create(struct el_linux_pipewire_ctx *ctx, unsigned int rate, unsigned int channels)
{
    struct el_linux_pipewire_stream_config config = {
        .name = EL_PIPEWIRE_GAME,
        .props = el_linux_pw_props(
            EL_LINUX_PW_KEY_MEDIA_TYPE,          "Audio",
            EL_LINUX_PW_KEY_MEDIA_CATEGORY,      "Playback",
            EL_LINUX_PW_KEY_MEDIA_ROLE,          "Game",
            EL_LINUX_PW_KEY_NODE_NAME,           EL_PIPEWIRE_GAME,
            EL_LINUX_PW_KEY_NODE_DESCRIPTION,    "Elainable BMS Game",
            EL_LINUX_PW_KEY_TARGET_OBJECT,       EL_PIPEWIRE_SINK,
            EL_LINUX_PW_KEY_NODE_DONT_MOVE,      "true",
            EL_LINUX_PW_KEY_NODE_DONT_RECONNECT, "true",
            NULL),
        .ring = &mix,
        .rate = rate,
        .channels = channels,
        .output = 1,
        .autoconnect = 1,
        .trim = 1,
    };

    el_lib_async_atomic_set(&opened, !el_linux_pipewire_stream_open(&game, ctx, &config));
}

void el_linux_pipewire_game_free(void)
{
    el_lib_async_atomic_set(&opened, 0);
    el_linux_pipewire_stream_close(&game);
}

void el_linux_pipewire_write(const int16_t *in, unsigned long n)
{
    if (el_lib_async_atomic_get(&opened))
    {
        el_linux_pipewire_ring_push(&mix, in, n);
    }
}
