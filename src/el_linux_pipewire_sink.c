#define _DEFAULT_SOURCE

#include "el_linux.h"
#include "el_linux_pipewire_node.h"
#include <unistd.h>

static struct pw_thread_loop *loop;
static struct pw_context *context;
static struct pw_core *core;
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

    sink = pw_core_create_object(core, "adapter", PW_TYPE_INTERFACE_Node, PW_VERSION_NODE, &p->dict, 0);
    pw_properties_free(p);
}

int el_linux_pipewire_open(unsigned int rate, unsigned int channels)
{
    if (loop)
    {
        return 0;
    }

    pw_init(NULL, NULL);

    loop = pw_thread_loop_new("el-pipewire", NULL);
    context = pw_context_new(pw_thread_loop_get_loop(loop), NULL, 0);
    core = context ? pw_context_connect(context, NULL, 0) : NULL;

    if (!core)
    {
        el_linux_pipewire_close();
        return 1;
    }

    el_linux_pipewire_link_init(core);
    sink_create();
    el_linux_pipewire_capture_create(core, rate, channels);
    el_linux_pipewire_game_create(core, rate, channels);

    if (pw_thread_loop_start(loop) < 0)
    {
        el_linux_pipewire_close();
        return 1;
    }

    usleep(200000);
    el_linux_pipewire_default_switch();

    return 0;
}

void el_linux_pipewire_close(void)
{
    if (!loop)
    {
        return;
    }

    el_linux_pipewire_default_restore();

    pw_thread_loop_stop(loop);

    el_linux_pipewire_capture_free();
    el_linux_pipewire_game_free();

    if (sink)
    {
        pw_proxy_destroy(sink);
    }

    el_linux_pipewire_link_free();

    if (core)
    {
        pw_core_disconnect(core);
    }

    if (context)
    {
        pw_context_destroy(context);
    }

    pw_thread_loop_destroy(loop);
    pw_deinit();

    loop = NULL;
    context = NULL;
    core = NULL;
    sink = NULL;
}
