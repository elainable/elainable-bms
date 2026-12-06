#include "el_linux_pw.h"
#include "el_lib_arr.h"
#include "el_debug.h"
#include <pipewire/pipewire.h>
#include <spa/param/audio/raw-utils.h>
#include <spa/param/props.h>
#include <spa/pod/pod.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

struct el_linux_pw {
    struct pw_thread_loop   *loop;
    struct pw_context       *context;
    struct pw_core          *core;
};

struct el_linux_pw_stream {
    struct pw_stream        *stream;
    struct spa_hook         listener;
    el_linux_pw_process_fn  fn;
    void                    *user;
    unsigned int            channels;
    int                     output;
};

struct el_linux_pw_registry {
    struct pw_registry      *registry;
    struct spa_hook         listener;
    el_linux_pw_global_fn   global;
    el_linux_pw_remove_fn   remove;
    void                    *user;
};

struct el_linux_pw_volume {
    struct pw_proxy         *proxy;
    struct spa_hook         listener;
    el_linux_pw_volume_fn   fn;
    void                    *user;
};

struct el_linux_pw *el_linux_pw_open(const char *name)
{
    struct el_linux_pw *pw = calloc(1, sizeof(*pw));

    if (!pw)
    {
        return NULL;
    }

    pw_init(NULL, NULL);

    pw->loop = pw_thread_loop_new(name, NULL);
    pw->context = pw->loop ? pw_context_new(pw_thread_loop_get_loop(pw->loop), NULL, 0) : NULL;
    pw->core = pw->context ? pw_context_connect(pw->context, NULL, 0) : NULL;

    if (!pw->core)
    {
        debug_warn("pw open %s: failed connect", name);
        el_linux_pw_close(pw);
        return NULL;
    }

    return pw;
}

int el_linux_pw_start(struct el_linux_pw *pw)
{
    return !pw || pw_thread_loop_start(pw->loop) < 0;
}

void el_linux_pw_stop(struct el_linux_pw *pw)
{
    if (pw)
    {
        pw_thread_loop_stop(pw->loop);
    }
}

void el_linux_pw_close(struct el_linux_pw *pw)
{
    if (!pw)
    {
        return;
    }

    if (pw->core)
    {
        pw_core_disconnect(pw->core);
    }

    if (pw->context)
    {
        pw_context_destroy(pw->context);
    }

    if (pw->loop)
    {
        pw_thread_loop_destroy(pw->loop);
    }

    pw_deinit();
    free(pw);
}

struct el_linux_pw_props *el_linux_pw_props(const char *key, ...)
{
    struct pw_properties *props = pw_properties_new(NULL, NULL);
    va_list args;

    va_start(args, key);

    for (; key; key = va_arg(args, const char *))
    {
        pw_properties_set(props, key, va_arg(args, const char *));
    }

    va_end(args);

    return (struct el_linux_pw_props *)props;
}

const char *el_linux_pw_props_get(const struct el_linux_pw_props *props, const char *key)
{
    return spa_dict_lookup((const struct spa_dict *)props, key);
}

static void on_process(void *data)
{
    struct el_linux_pw_stream *s = data;
    struct pw_buffer *b = pw_stream_dequeue_buffer(s->stream);

    if (!b)
    {
        return;
    }

    struct spa_data *d = &b->buffer->datas[0];
    float *samples = d->data;

    if (samples && s->output)
    {
        unsigned long n = d->maxsize / sizeof(float);

        if (b->requested && b->requested * s->channels < n)
        {
            n = b->requested * s->channels;
        }

        s->fn(s->user, samples, n);

        *d->chunk = (struct spa_chunk){
            .stride = sizeof(float) * s->channels,
            .size = n * sizeof(float),
        };
    }
    else if (samples)
    {
        s->fn(s->user, SPA_PTROFF(samples, d->chunk->offset, float), d->chunk->size / sizeof(float));
    }

    pw_stream_queue_buffer(s->stream, b);
}

static const struct pw_stream_events stream_events = {
    PW_VERSION_STREAM_EVENTS,
    .process = on_process,
};

static const struct spa_pod *stream_format(struct spa_pod_builder *builder, unsigned int rate, unsigned int channels)
{
    struct spa_audio_info_raw info = {
        .format = SPA_AUDIO_FORMAT_F32,
        .rate = rate,
        .channels = channels,
        .position = { SPA_AUDIO_CHANNEL_FL, SPA_AUDIO_CHANNEL_FR },
    };

    return spa_format_audio_raw_build(builder, SPA_PARAM_EnumFormat, &info);
}

struct el_linux_pw_stream *el_linux_pw_stream_open(
    struct el_linux_pw *pw,
    const struct el_linux_pw_stream_config *config,
    el_linux_pw_process_fn fn,
    void *user
)
{
    struct el_linux_pw_stream *s = calloc(1, sizeof(*s));
    struct pw_properties *props = (struct pw_properties *)config->props;

    if (!s)
    {
        pw_properties_free(props);
        return NULL;
    }

    *s = (struct el_linux_pw_stream){
        .stream = pw_stream_new(pw->core, config->name, props),
        .fn = fn,
        .user = user,
        .channels = config->channels,
        .output = config->output,
    };

    if (!s->stream)
    {
        free(s);
        return NULL;
    }

    pw_stream_add_listener(s->stream, &s->listener, &stream_events, s);

    uint8_t buf[1024];
    struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(buf, sizeof(buf));
    const struct spa_pod *format = stream_format(&builder, config->rate, config->channels);
    enum pw_direction direction = config->output ? PW_DIRECTION_OUTPUT : PW_DIRECTION_INPUT;
    enum pw_stream_flags flags = PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS;

    if (config->autoconnect)
    {
        flags |= PW_STREAM_FLAG_AUTOCONNECT;
    }

    if (pw_stream_connect(s->stream, direction, PW_ID_ANY, flags, &format, 1) < 0)
    {
        debug_warn("pw stream %s: failed connect", config->name);
        el_linux_pw_stream_close(s);
        return NULL;
    }

    return s;
}

void el_linux_pw_stream_close(struct el_linux_pw_stream *stream)
{
    if (!stream)
    {
        return;
    }

    pw_stream_destroy(stream->stream);
    free(stream);
}

static struct el_linux_pw_object *object_create(struct el_linux_pw *pw, const char *factory, const char *type, uint32_t version, struct pw_properties *props)
{
    void *object = pw_core_create_object(pw->core, factory, type, version, &props->dict, 0);

    pw_properties_free(props);

    return object;
}

struct el_linux_pw_object *el_linux_pw_node_create(struct el_linux_pw *pw, struct el_linux_pw_props *props)
{
    return object_create(pw, "adapter", PW_TYPE_INTERFACE_Node, PW_VERSION_NODE, (struct pw_properties *)props);
}

struct el_linux_pw_object *el_linux_pw_link_create(struct el_linux_pw *pw, uint32_t out_port, uint32_t in_port)
{
    struct pw_properties *props = pw_properties_new(PW_KEY_OBJECT_LINGER, "false", NULL);

    pw_properties_setf(props, PW_KEY_LINK_OUTPUT_PORT, "%u", out_port);
    pw_properties_setf(props, PW_KEY_LINK_INPUT_PORT, "%u", in_port);

    return object_create(pw, "link-factory", PW_TYPE_INTERFACE_Link, PW_VERSION_LINK, props);
}

void el_linux_pw_object_destroy(struct el_linux_pw_object *object)
{
    if (object)
    {
        pw_proxy_destroy((struct pw_proxy *)object);
    }
}

static enum el_linux_pw_type global_type(const char *type)
{
    if (!strcmp(type, PW_TYPE_INTERFACE_Node))
    {
        return EL_LINUX_PW_NODE;
    }

    if (!strcmp(type, PW_TYPE_INTERFACE_Port))
    {
        return EL_LINUX_PW_PORT;
    }

    if (!strcmp(type, PW_TYPE_INTERFACE_Link))
    {
        return EL_LINUX_PW_LINK;
    }

    return EL_LINUX_PW_OTHER;
}

static void on_global(void *data, uint32_t id, uint32_t permissions, const char *type, uint32_t version, const struct spa_dict *props)
{
    struct el_linux_pw_registry *r = data;

    (void)permissions;
    (void)version;

    if (props)
    {
        r->global(r->user, id, global_type(type), (const struct el_linux_pw_props *)props);
    }
}

static void on_global_remove(void *data, uint32_t id)
{
    struct el_linux_pw_registry *r = data;

    r->remove(r->user, id);
}

static const struct pw_registry_events registry_events = {
    PW_VERSION_REGISTRY_EVENTS,
    .global = on_global,
    .global_remove = on_global_remove,
};

struct el_linux_pw_registry *el_linux_pw_registry_open(
    struct el_linux_pw *pw,
    el_linux_pw_global_fn global,
    el_linux_pw_remove_fn remove,
    void *user
)
{
    struct el_linux_pw_registry *r = calloc(1, sizeof(*r));

    if (!r)
    {
        return NULL;
    }

    *r = (struct el_linux_pw_registry){
        .registry = pw_core_get_registry(pw->core, PW_VERSION_REGISTRY, 0),
        .global = global,
        .remove = remove,
        .user = user,
    };

    if (!r->registry)
    {
        free(r);
        return NULL;
    }

    pw_registry_add_listener(r->registry, &r->listener, &registry_events, r);

    return r;
}

void el_linux_pw_registry_close(struct el_linux_pw_registry *registry)
{
    if (!registry)
    {
        return;
    }

    pw_proxy_destroy((struct pw_proxy *)registry->registry);
    free(registry);
}

static float volume_avg(const struct spa_pod *pod)
{
    const struct spa_pod_array *arr = (const struct spa_pod_array *)pod;

    if (pod->type != SPA_TYPE_Array || SPA_POD_ARRAY_VALUE_TYPE(arr) != SPA_TYPE_Float)
    {
        return -1;
    }

    const float *volumes = SPA_POD_ARRAY_VALUES(arr);
    uint32_t n = SPA_POD_ARRAY_N_VALUES(arr);
    float sum = 0;

    el_lib_arr_sum(volumes, n, sum);

    return n ? sum / n : -1;
}

static int mute_get(const struct spa_pod *pod)
{
    return pod->type == SPA_TYPE_Bool && *(const int32_t *)SPA_POD_BODY_CONST(pod);
}

static const struct spa_pod_prop *prop_next(const struct spa_pod_prop *prop)
{
    return SPA_PTROFF(prop, sizeof(*prop) + SPA_ROUND_UP_N(prop->value.size, 8), const struct spa_pod_prop);
}

static void on_param(void *data, int seq, uint32_t id, uint32_t index, uint32_t next, const struct spa_pod *param)
{
    struct el_linux_pw_volume *v = data;
    float volume = -1;
    int mute = 0;

    (void)seq;
    (void)index;
    (void)next;

    if (id != SPA_PARAM_Props || !param || param->type != SPA_TYPE_Object)
    {
        return;
    }

    const struct spa_pod_object *obj = (const struct spa_pod_object *)param;
    const void *end = SPA_PTROFF(&obj->body, obj->pod.size, void);

    for (const struct spa_pod_prop *prop = (const void *)(&obj->body + 1); (const void *)(prop + 1) <= end; prop = prop_next(prop))
    {
        if (prop->key == SPA_PROP_channelVolumes)
        {
            volume = volume_avg(&prop->value);
        }
        else if (prop->key == SPA_PROP_mute)
        {
            mute = mute_get(&prop->value);
        }
    }

    v->fn(v->user, volume, mute);
}

static const struct pw_node_events node_events = {
    PW_VERSION_NODE_EVENTS,
    .param = on_param,
};

struct el_linux_pw_volume *el_linux_pw_volume_watch(
    struct el_linux_pw_registry *registry,
    uint32_t id,
    el_linux_pw_volume_fn fn,
    void *user
)
{
    struct el_linux_pw_volume *v = calloc(1, sizeof(*v));
    uint32_t ids[] = { SPA_PARAM_Props };

    if (!v)
    {
        return NULL;
    }

    *v = (struct el_linux_pw_volume){
        .proxy = pw_registry_bind(registry->registry, id, PW_TYPE_INTERFACE_Node, PW_VERSION_NODE, 0),
        .fn = fn,
        .user = user,
    };

    if (!v->proxy)
    {
        free(v);
        return NULL;
    }

    pw_proxy_add_object_listener(v->proxy, &v->listener, &node_events, v);
    pw_node_subscribe_params((struct pw_node *)v->proxy, ids, 1);

    return v;
}

void el_linux_pw_volume_close(struct el_linux_pw_volume *volume)
{
    if (!volume)
    {
        return;
    }

    pw_proxy_destroy(volume->proxy);
    free(volume);
}
