#define _DEFAULT_SOURCE

#include "el_linux.h"
#include "el_audio_ring.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>

#define SINK_NAME "elainable-bms"
#define CAPTURE_NAME "elainable-bms-apps"
#define GAME_NAME "elainable-bms-game"
#define PORT_MAX 512
#define LINK_MAX 256
#define SELF_MAX 32
#define BLOCK 1024

struct port {
    uint32_t    id;
    uint32_t    node;
    int         out;
    char        channel[8];
};

struct link {
    uint32_t    id;
    uint32_t    out_node;
    uint32_t    out_port;
    uint32_t    in_port;
    int         done;
};

static struct el_audio_ring apps;
static struct el_audio_ring mix;
static _Atomic int opened;

static struct pw_thread_loop *loop;
static struct pw_context *context;
static struct pw_core *core;
static struct pw_registry *registry;
static struct spa_hook registry_listener;
static struct pw_proxy *sink;
static struct pw_stream *capture;
static struct spa_hook capture_listener;
static struct pw_stream *game;
static struct spa_hook game_listener;
static unsigned int game_channels;

static struct port ports[PORT_MAX];
static int port_count;
static struct link links[LINK_MAX];
static int link_count;
static uint32_t self[SELF_MAX];
static int self_count;
static uint32_t sink_node = SPA_ID_INVALID;
static uint32_t capture_node = SPA_ID_INVALID;

static uint32_t prop_id(const struct spa_dict *props, const char *key)
{
    const char *v = spa_dict_lookup(props, key);

    return v ? (uint32_t)atoi(v) : SPA_ID_INVALID;
}

static int is_self(uint32_t node)
{
    for (int i = 0; i < self_count; i++)
    {
        if (self[i] == node)
        {
            return 1;
        }
    }

    return 0;
}

static struct port *port_find(uint32_t id)
{
    for (int i = 0; i < port_count; i++)
    {
        if (ports[i].id == id)
        {
            return &ports[i];
        }
    }

    return NULL;
}

static struct port *capture_port(const char *channel)
{
    for (int i = 0; i < port_count; i++)
    {
        if (ports[i].node == capture_node && !ports[i].out && !strcmp(ports[i].channel, channel))
        {
            return &ports[i];
        }
    }

    return NULL;
}

static void link_create(uint32_t out_port, uint32_t in_port)
{
    char out[16];
    char in[16];

    snprintf(out, sizeof(out), "%u", out_port);
    snprintf(in, sizeof(in), "%u", in_port);

    struct pw_properties *p = pw_properties_new(
        PW_KEY_LINK_OUTPUT_PORT, out,
        PW_KEY_LINK_INPUT_PORT, in,
        PW_KEY_OBJECT_LINGER, "false",
        NULL);

    pw_core_create_object(core, "link-factory", PW_TYPE_INTERFACE_Link, PW_VERSION_LINK, &p->dict, 0);
    pw_properties_free(p);
}

static void links_sync(void)
{
    for (int i = 0; i < link_count; i++)
    {
        struct link *l = &links[i];

        if (l->done || is_self(l->out_node))
        {
            l->done = 1;
            continue;
        }

        struct port *in = port_find(l->in_port);
        struct port *target = in ? capture_port(in->channel) : NULL;

        if (target)
        {
            link_create(l->out_port, target->id);
            l->done = 1;
        }
    }
}

static void on_global(void *data, uint32_t id, uint32_t permissions, const char *type, uint32_t version, const struct spa_dict *props)
{
    (void)data;
    (void)permissions;
    (void)version;

    if (!props)
    {
        return;
    }

    if (!strcmp(type, PW_TYPE_INTERFACE_Node))
    {
        const char *name = spa_dict_lookup(props, PW_KEY_NODE_NAME);
        const char *pid = spa_dict_lookup(props, PW_KEY_APP_PROCESS_ID);

        if (name && !strcmp(name, SINK_NAME))
        {
            sink_node = id;
        }

        if (name && !strcmp(name, CAPTURE_NAME))
        {
            capture_node = id;
        }

        int own = name && !strcmp(name, GAME_NAME);

        if ((own || (pid && atoi(pid) == getpid())) && self_count < SELF_MAX)
        {
            self[self_count++] = id;
        }
    }
    else if (!strcmp(type, PW_TYPE_INTERFACE_Port) && port_count < PORT_MAX)
    {
        const char *dir = spa_dict_lookup(props, PW_KEY_PORT_DIRECTION);
        const char *channel = spa_dict_lookup(props, PW_KEY_AUDIO_CHANNEL);
        struct port *p = &ports[port_count++];

        p->id = id;
        p->node = prop_id(props, PW_KEY_NODE_ID);
        p->out = dir && !strcmp(dir, "out");
        snprintf(p->channel, sizeof(p->channel), "%s", channel ? channel : "");
    }
    else if (!strcmp(type, PW_TYPE_INTERFACE_Link) && link_count < LINK_MAX)
    {
        if (sink_node == SPA_ID_INVALID || prop_id(props, PW_KEY_LINK_INPUT_NODE) != sink_node)
        {
            return;
        }

        links[link_count++] = (struct link){
            .id = id,
            .out_node = prop_id(props, PW_KEY_LINK_OUTPUT_NODE),
            .out_port = prop_id(props, PW_KEY_LINK_OUTPUT_PORT),
            .in_port = prop_id(props, PW_KEY_LINK_INPUT_PORT),
        };
    }
    else
    {
        return;
    }

    links_sync();
}

static void on_global_remove(void *data, uint32_t id)
{
    (void)data;

    for (int i = 0; i < port_count; i++)
    {
        if (ports[i].id == id)
        {
            ports[i--] = ports[--port_count];
        }
    }

    for (int i = 0; i < link_count; i++)
    {
        if (links[i].id == id)
        {
            links[i--] = links[--link_count];
        }
    }

    for (int i = 0; i < self_count; i++)
    {
        if (self[i] == id)
        {
            self[i--] = self[--self_count];
        }
    }
}

static const struct pw_registry_events registry_events = {
    PW_VERSION_REGISTRY_EVENTS,
    .global = on_global,
    .global_remove = on_global_remove,
};

static void on_process(void *user)
{
    (void)user;

    struct pw_buffer *b = pw_stream_dequeue_buffer(capture);
    if (!b)
    {
        return;
    }

    struct spa_data *d = &b->buffer->datas[0];

    if (d->data)
    {
        el_audio_ring_write(&apps, SPA_PTROFF(d->data, d->chunk->offset, const float), d->chunk->size / sizeof(float));
    }

    pw_stream_queue_buffer(capture, b);
}

static const struct pw_stream_events capture_events = {
    PW_VERSION_STREAM_EVENTS,
    .process = on_process,
};

static void on_game_process(void *user)
{
    (void)user;

    struct pw_buffer *b = pw_stream_dequeue_buffer(game);
    if (!b)
    {
        return;
    }

    struct spa_data *d = &b->buffer->datas[0];
    float *dst = d->data;

    if (!dst)
    {
        pw_stream_queue_buffer(game, b);
        return;
    }

    unsigned long n = d->maxsize / sizeof(float);
    if (b->requested)
    {
        unsigned long want = b->requested * game_channels;
        n = want < n ? want : n;
    }

    unsigned long used = el_audio_ring_used(&mix);
    float skip[BLOCK];

    while (used > n * 2)
    {
        unsigned long count = used - n * 2 < BLOCK ? used - n * 2 : BLOCK;

        used -= el_audio_ring_read(&mix, skip, count);
    }

    unsigned long got = el_audio_ring_read(&mix, dst, n);
    for (unsigned long i = got; i < n; i++)
    {
        dst[i] = 0;
    }

    d->chunk->offset = 0;
    d->chunk->stride = sizeof(float) * game_channels;
    d->chunk->size = n * sizeof(float);

    pw_stream_queue_buffer(game, b);
}

static const struct pw_stream_events game_events = {
    PW_VERSION_STREAM_EVENTS,
    .process = on_game_process,
};

static void game_create(unsigned int rate, unsigned int channels)
{
    game_channels = channels;
    game = pw_stream_new(core, GAME_NAME,
        pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio",
            PW_KEY_MEDIA_CATEGORY, "Playback",
            PW_KEY_MEDIA_ROLE, "Game",
            PW_KEY_NODE_NAME, GAME_NAME,
            PW_KEY_NODE_DESCRIPTION, "Elainable BMS Game",
            PW_KEY_TARGET_OBJECT, SINK_NAME,
            "node.dont-move", "true",
            PW_KEY_NODE_DONT_RECONNECT, "true",
            NULL));

    pw_stream_add_listener(game, &game_listener, &game_events, NULL);

    uint8_t buf[1024];
    struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(buf, sizeof(buf));
    const struct spa_pod *params[1] = {
        spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat,
            &SPA_AUDIO_INFO_RAW_INIT(.format = SPA_AUDIO_FORMAT_F32, .channels = channels, .rate = rate,
                .position = { SPA_AUDIO_CHANNEL_FL, SPA_AUDIO_CHANNEL_FR })),
    };

    pw_stream_connect(game, PW_DIRECTION_OUTPUT, PW_ID_ANY,
        PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS, params, 1);
}

static void sink_create(void)
{
    struct pw_properties *p = pw_properties_new(
        "factory.name", "support.null-audio-sink",
        PW_KEY_NODE_NAME, SINK_NAME,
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

static void capture_create(unsigned int rate, unsigned int channels)
{
    capture = pw_stream_new(core, CAPTURE_NAME,
        pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio",
            PW_KEY_MEDIA_CATEGORY, "Capture",
            PW_KEY_NODE_NAME, CAPTURE_NAME,
            PW_KEY_NODE_DESCRIPTION, "Elainable BMS Apps",
            PW_KEY_NODE_AUTOCONNECT, "false",
            NULL));

    pw_stream_add_listener(capture, &capture_listener, &capture_events, NULL);

    uint8_t buf[1024];
    struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(buf, sizeof(buf));
    const struct spa_pod *params[1] = {
        spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat,
            &SPA_AUDIO_INFO_RAW_INIT(.format = SPA_AUDIO_FORMAT_F32, .channels = channels, .rate = rate,
                .position = { SPA_AUDIO_CHANNEL_FL, SPA_AUDIO_CHANNEL_FR })),
    };

    pw_stream_connect(capture, PW_DIRECTION_INPUT, PW_ID_ANY,
        PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS, params, 1);
}

unsigned long el_linux_pipewire_read(float *out, unsigned long n)
{
    return el_audio_ring_read(&apps, out, n);
}

void el_linux_pipewire_write(const int16_t *in, unsigned long n)
{
    float block[BLOCK];

    if (!atomic_load(&opened))
    {
        return;
    }

    while (n)
    {
        unsigned long count = n < BLOCK ? n : BLOCK;

        for (unsigned long i = 0; i < count; i++)
        {
            block[i] = in[i] / 32768.0f;
        }

        el_audio_ring_write(&mix, block, count);
        in += count;
        n -= count;
    }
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

    registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
    pw_registry_add_listener(registry, &registry_listener, &registry_events, NULL);

    sink_create();
    capture_create(rate, channels);
    game_create(rate, channels);

    if (pw_thread_loop_start(loop) < 0)
    {
        el_linux_pipewire_close();
        return 1;
    }

    atomic_store(&opened, 1);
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

    atomic_store(&opened, 0);
    el_linux_pipewire_default_restore();

    pw_thread_loop_stop(loop);

    if (capture)
    {
        pw_stream_destroy(capture);
    }

    if (game)
    {
        pw_stream_destroy(game);
    }

    if (sink)
    {
        pw_proxy_destroy(sink);
    }

    if (registry)
    {
        pw_proxy_destroy((struct pw_proxy *)registry);
    }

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
    registry = NULL;
    sink = NULL;
    capture = NULL;
    game = NULL;
    port_count = 0;
    link_count = 0;
    self_count = 0;
    sink_node = SPA_ID_INVALID;
    capture_node = SPA_ID_INVALID;
}
