#define _DEFAULT_SOURCE

#include "el_linux.h"
#include "el_lib_async.h"
#include "el_linux_pipewire_node.h"
#include "el_debug.h"
#include "el_lib_arr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <spa/param/props.h>
#include <spa/pod/pod.h>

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

static struct pw_core *link_core;
static struct pw_registry *registry;
static struct spa_hook listener;

static struct port ports[PORT_MAX];
static int port_count;
static struct link links[LINK_MAX];
static int link_count;
static uint32_t self[SELF_MAX];
static int self_count;
static uint32_t sink_node = SPA_ID_INVALID;
static uint32_t capture_node = SPA_ID_INVALID;

static struct pw_proxy *sink_proxy;
static struct spa_hook sink_listener;
static el_lib_async_atomic gain = GAIN_ONE;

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

    pw_core_create_object(link_core, "link-factory", PW_TYPE_INTERFACE_Link, PW_VERSION_LINK, &p->dict, 0);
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

static float prop_volume(const struct spa_pod *value)
{
    const struct spa_pod_array *arr = (const struct spa_pod_array *)value;

    if (value->type != SPA_TYPE_Array || SPA_POD_ARRAY_VALUE_TYPE(arr) != SPA_TYPE_Float)
    {
        return -1;
    }

    const float *volumes = SPA_POD_ARRAY_VALUES(arr);
    uint32_t n = SPA_POD_ARRAY_N_VALUES(arr);
    float sum = 0;

    el_lib_arr_sum(volumes, n, sum);

    return n ? sum / n : -1;
}

static void on_sink_param(void *data, int seq, uint32_t id, uint32_t index, uint32_t next, const struct spa_pod *param)
{
    (void)data;
    (void)seq;
    (void)index;
    (void)next;

    if (id != SPA_PARAM_Props || !param || param->type != SPA_TYPE_Object)
    {
        return;
    }

    const struct spa_pod_object *obj = (const struct spa_pod_object *)param;
    const uint8_t *pos = SPA_PTROFF(&obj->body, sizeof(struct spa_pod_object_body), const uint8_t);
    const uint8_t *end = SPA_PTROFF(&obj->body, obj->pod.size, const uint8_t);
    float volume = -1;
    int mute = 0;

    while (pos + sizeof(struct spa_pod_prop) <= end)
    {
        const struct spa_pod_prop *prop = (const struct spa_pod_prop *)pos;

        if (prop->key == SPA_PROP_channelVolumes)
        {
            volume = prop_volume(&prop->value);
        }
        else if (prop->key == SPA_PROP_mute && prop->value.type == SPA_TYPE_Bool)
        {
            mute = *(const int32_t *)SPA_POD_BODY_CONST(&prop->value);
        }

        pos += sizeof(struct spa_pod_prop) + SPA_ROUND_UP_N(prop->value.size, 8);
    }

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

static const struct pw_node_events sink_events = {
    PW_VERSION_NODE_EVENTS,
    .param = on_sink_param,
};

static void sink_watch(uint32_t id)
{
    uint32_t ids[] = { SPA_PARAM_Props };

    if (sink_proxy)
    {
        return;
    }

    sink_proxy = pw_registry_bind(registry, id, PW_TYPE_INTERFACE_Node, PW_VERSION_NODE, 0);

    if (sink_proxy)
    {
        pw_proxy_add_object_listener(sink_proxy, &sink_listener, &sink_events, NULL);
        pw_node_subscribe_params((struct pw_node *)sink_proxy, ids, 1);
    }
}

static void node_add(uint32_t id, const struct spa_dict *props)
{
    const char *name = spa_dict_lookup(props, PW_KEY_NODE_NAME);
    const char *pid = spa_dict_lookup(props, PW_KEY_APP_PROCESS_ID);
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

static void port_add(uint32_t id, const struct spa_dict *props)
{
    const char *dir = spa_dict_lookup(props, PW_KEY_PORT_DIRECTION);
    const char *channel = spa_dict_lookup(props, PW_KEY_AUDIO_CHANNEL);
    struct port *p = &ports[port_count++];

    p->id = id;
    p->node = prop_id(props, PW_KEY_NODE_ID);
    p->out = dir && !strcmp(dir, "out");
    snprintf(p->channel, sizeof(p->channel), "%s", channel ? channel : "");
}

static void link_add(uint32_t id, const struct spa_dict *props)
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
        node_add(id, props);
    }
    else if (!strcmp(type, PW_TYPE_INTERFACE_Port) && port_count < PORT_MAX)
    {
        port_add(id, props);
    }
    else if (!strcmp(type, PW_TYPE_INTERFACE_Link) && link_count < LINK_MAX)
    {
        link_add(id, props);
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

static const struct pw_registry_events events = {
    PW_VERSION_REGISTRY_EVENTS,
    .global = on_global,
    .global_remove = on_global_remove,
};

void el_linux_pipewire_link_init(struct pw_core *core)
{
    link_core = core;
    registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
    pw_registry_add_listener(registry, &listener, &events, NULL);
}

int el_linux_pipewire_gain(void)
{
    return el_lib_async_atomic_get(&gain);
}

void el_linux_pipewire_link_free(void)
{
    if (sink_proxy)
    {
        pw_proxy_destroy(sink_proxy);
        sink_proxy = NULL;
    }

    el_lib_async_atomic_set(&gain, GAIN_ONE);

    if (registry)
    {
        pw_proxy_destroy((struct pw_proxy *)registry);
    }

    link_core = NULL;
    registry = NULL;
    port_count = 0;
    link_count = 0;
    self_count = 0;
    sink_node = SPA_ID_INVALID;
    capture_node = SPA_ID_INVALID;
}
