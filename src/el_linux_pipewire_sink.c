#include "el_linux.h"
#include "el_linux_pipewire_node.h"

static struct el_linux_pipewire_ctx ctx;
static struct pw_proxy *sink;

static void sink_create(void)
{
    struct pw_properties *p = pw_properties_new(
        "factory.name", "support.null-audio-sink",
        PW_KEY_NODE_NAME, EL_PIPEWIRE_SINK,
        PW_KEY_NODE_DESCRIPTION, "Elainable BMS",
        PW_KEY_MEDIA_CLASS, "Audio/Sink",
        PW_KEY_PRIORITY_SESSION, "2000",
        PW_KEY_OBJECT_LINGER, "false",
        "audio.position", "FL,FR",
        "monitor.channel-volumes", "true",
        NULL);

    sink = pw_core_create_object(ctx.core, "adapter", PW_TYPE_INTERFACE_Node, PW_VERSION_NODE, &p->dict, 0);
    pw_properties_free(p);
}

int el_linux_pipewire_open(unsigned int rate, unsigned int channels)
{
    if (ctx.loop)
    {
        return 0;
    }

    if (el_linux_pipewire_ctx_init(&ctx, "el-pipewire"))
    {
        return 1;
    }

    el_linux_pipewire_link_init(ctx.core);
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
    if (!ctx.loop)
    {
        return;
    }

    el_linux_pipewire_ctx_stop(&ctx);

    el_linux_pipewire_capture_free();
    el_linux_pipewire_game_free();

    if (sink)
    {
        pw_proxy_destroy(sink);
        sink = NULL;
    }

    el_linux_pipewire_link_free();
    el_linux_pipewire_ctx_free(&ctx);
}
