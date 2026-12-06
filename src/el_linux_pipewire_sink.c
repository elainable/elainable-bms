#include "el_linux.h"
#include "el_linux_pipewire_node.h"
#include "el_linux_pw.h"

static struct el_linux_pipewire_ctx ctx;
static struct el_linux_pw_object *sink;

static void sink_create(void)
{
    struct el_linux_pw_props *p = el_linux_pw_props(
        EL_LINUX_PW_KEY_FACTORY_NAME,            "support.null-audio-sink",
        EL_LINUX_PW_KEY_NODE_NAME,               EL_PIPEWIRE_SINK,
        EL_LINUX_PW_KEY_NODE_DESCRIPTION,        "Elainable BMS",
        EL_LINUX_PW_KEY_MEDIA_CLASS,             "Audio/Sink",
        EL_LINUX_PW_KEY_PRIORITY_SESSION,        "2000",
        EL_LINUX_PW_KEY_OBJECT_LINGER,           "false",
        EL_LINUX_PW_KEY_AUDIO_POSITION,          "FL,FR",
        EL_LINUX_PW_KEY_MONITOR_CHANNEL_VOLUMES, "true",
        NULL);

    sink = el_linux_pw_node_create(ctx.pw, p);
}

int el_linux_pipewire_open(unsigned int rate, unsigned int channels)
{
    if (ctx.pw)
    {
        return 0;
    }

    if (el_linux_pipewire_ctx_init(&ctx, "el-pipewire"))
    {
        return 1;
    }

    el_linux_pipewire_link_init(ctx.pw);
    sink_create();
    el_linux_pipewire_capture_create(&ctx, rate, channels);
    el_linux_pipewire_game_create(&ctx, rate, channels);

    if (el_linux_pipewire_ctx_start(&ctx))
    {
        el_linux_pipewire_close();
        return 1;
    }

    return 0;
}

void el_linux_pipewire_close(void)
{
    if (!ctx.pw)
    {
        return;
    }

    el_linux_pipewire_ctx_stop(&ctx);

    el_linux_pipewire_capture_free();
    el_linux_pipewire_game_free();

    el_linux_pw_object_destroy(sink);
    sink = NULL;

    el_linux_pipewire_link_free();
    el_linux_pipewire_ctx_free(&ctx);
}
