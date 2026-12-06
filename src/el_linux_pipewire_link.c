#define _DEFAULT_SOURCE

#include "el_linux.h"
#include "el_lib_async.h"
#include "el_linux_pipewire_node.h"
#include "el_linux_pw.h"
#include "el_debug.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PORT_MAX 512
#define LINK_MAX 256
#define SELF_MAX 32
#define GAIN_ONE 65536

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

static struct el_linux_pw *link_pw;
static struct el_linux_pw_registry *registry;

static struct port ports[PORT_MAX];
static int port_count;
static struct link links[LINK_MAX];
static int link_count;
static uint32_t self[SELF_MAX];
static int self_count;
static uint32_t sink_node = EL_LINUX_PW_ID_NONE;
static uint32_t capture_node = EL_LINUX_PW_ID_NONE;

static struct el_linux_pw_volume *sink_volume;
static el_lib_async_atomic gain = GAIN_ONE;

static uint32_t prop_id(const struct el_linux_pw_props *props, const char *key)
{
    const char *v = el_linux_pw_props_get(props, key);

    return v ? (uint32_t)atoi(v) : EL_LINUX_PW_ID_NONE;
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
            el_linux_pw_link_create(link_pw, l->out_port, target->id);
            l->done = 1;
        }
    }
}

static void on_volume(void *user, float volume, int mute)
{
    (void)user;

    if (mute)
    {
        el_lib_async_atomic_set(&gain, 0);
    }
    else if (volume >= 0)
    {
        el_lib_async_atomic_set(&gain, (int)(volume * GAIN_ONE + 0.5f));
    }

    debug_info("pipewire: volume %.3f mute %d", volume, mute);
}

static void sink_watch(uint32_t id)
{
    if (!sink_volume)
    {
        sink_volume = el_linux_pw_volume_watch(registry, id, on_volume, NULL);
    }
}

static void node_add(uint32_t id, const struct el_linux_pw_props *props)
{
    const char *name = el_linux_pw_props_get(props, EL_LINUX_PW_KEY_NODE_NAME);
    const char *pid = el_linux_pw_props_get(props, EL_LINUX_PW_KEY_APPLICATION_PROCESS_ID);
    int own = name && !strcmp(name, EL_PIPEWIRE_GAME);

    if (name && !strcmp(name, EL_PIPEWIRE_SINK))
    {
        sink_node = id;
        sink_watch(id);
    }

    if (name && !strcmp(name, EL_PIPEWIRE_CAPTURE))
    {
        capture_node = id;
    }

    if ((own || (pid && atoi(pid) == getpid())) && self_count < SELF_MAX)
    {
        self[self_count++] = id;
    }
}

static void port_add(uint32_t id, const struct el_linux_pw_props *props)
{
    const char *dir = el_linux_pw_props_get(props, EL_LINUX_PW_KEY_PORT_DIRECTION);
    const char *channel = el_linux_pw_props_get(props, EL_LINUX_PW_KEY_AUDIO_CHANNEL);
    struct port *p = &ports[port_count++];

    p->id = id;
    p->node = prop_id(props, EL_LINUX_PW_KEY_NODE_ID);
    p->out = dir && !strcmp(dir, "out");
    snprintf(p->channel, sizeof(p->channel), "%s", channel ? channel : "");
}

static void link_add(uint32_t id, const struct el_linux_pw_props *props)
{
    if (sink_node == EL_LINUX_PW_ID_NONE || prop_id(props, EL_LINUX_PW_KEY_LINK_INPUT_NODE) != sink_node)
    {
        return;
    }

    links[link_count++] = (struct link){
        .id = id,
        .out_node = prop_id(props, EL_LINUX_PW_KEY_LINK_OUTPUT_NODE),
        .out_port = prop_id(props, EL_LINUX_PW_KEY_LINK_OUTPUT_PORT),
        .in_port = prop_id(props, EL_LINUX_PW_KEY_LINK_INPUT_PORT),
    };
}

static void on_global(void *user, uint32_t id, enum el_linux_pw_type type, const struct el_linux_pw_props *props)
{
    (void)user;

    if (type == EL_LINUX_PW_NODE)
    {
        node_add(id, props);
    }
    else if (type == EL_LINUX_PW_PORT && port_count < PORT_MAX)
    {
        port_add(id, props);
    }
    else if (type == EL_LINUX_PW_LINK && link_count < LINK_MAX)
    {
        link_add(id, props);
    }
    else
    {
        return;
    }

    links_sync();
}

static void on_global_remove(void *user, uint32_t id)
{
    (void)user;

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

void el_linux_pipewire_link_init(struct el_linux_pw *pw)
{
    link_pw = pw;
    registry = el_linux_pw_registry_open(pw, on_global, on_global_remove, NULL);
}

int el_linux_pipewire_gain(void)
{
    return el_lib_async_atomic_get(&gain);
}

void el_linux_pipewire_link_free(void)
{
    el_linux_pw_volume_close(sink_volume);
    sink_volume = NULL;

    el_lib_async_atomic_set(&gain, GAIN_ONE);

    el_linux_pw_registry_close(registry);

    link_pw = NULL;
    registry = NULL;
    port_count = 0;
    link_count = 0;
    self_count = 0;
    sink_node = EL_LINUX_PW_ID_NONE;
    capture_node = EL_LINUX_PW_ID_NONE;
}
