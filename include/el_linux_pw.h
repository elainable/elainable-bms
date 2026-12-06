#ifndef EL_LINUX_PW_H
#define EL_LINUX_PW_H

#include <stdint.h>

#define EL_LINUX_PW_ID_NONE 0xffffffffu

#define EL_LINUX_PW_KEY_MEDIA_TYPE              "media.type"
#define EL_LINUX_PW_KEY_MEDIA_CATEGORY          "media.category"
#define EL_LINUX_PW_KEY_MEDIA_ROLE              "media.role"
#define EL_LINUX_PW_KEY_MEDIA_CLASS             "media.class"
#define EL_LINUX_PW_KEY_NODE_NAME               "node.name"
#define EL_LINUX_PW_KEY_NODE_DESCRIPTION        "node.description"
#define EL_LINUX_PW_KEY_NODE_AUTOCONNECT        "node.autoconnect"
#define EL_LINUX_PW_KEY_NODE_DONT_MOVE          "node.dont-move"
#define EL_LINUX_PW_KEY_NODE_DONT_RECONNECT     "node.dont-reconnect"
#define EL_LINUX_PW_KEY_NODE_LATENCY            "node.latency"
#define EL_LINUX_PW_KEY_NODE_RATE               "node.rate"
#define EL_LINUX_PW_KEY_NODE_ID                 "node.id"
#define EL_LINUX_PW_KEY_TARGET_OBJECT           "target.object"
#define EL_LINUX_PW_KEY_FACTORY_NAME            "factory.name"
#define EL_LINUX_PW_KEY_PRIORITY_SESSION        "priority.session"
#define EL_LINUX_PW_KEY_OBJECT_LINGER           "object.linger"
#define EL_LINUX_PW_KEY_AUDIO_POSITION          "audio.position"
#define EL_LINUX_PW_KEY_AUDIO_CHANNEL           "audio.channel"
#define EL_LINUX_PW_KEY_MONITOR_CHANNEL_VOLUMES "monitor.channel-volumes"
#define EL_LINUX_PW_KEY_APPLICATION_PROCESS_ID  "application.process.id"
#define EL_LINUX_PW_KEY_PORT_DIRECTION          "port.direction"
#define EL_LINUX_PW_KEY_LINK_INPUT_NODE         "link.input.node"
#define EL_LINUX_PW_KEY_LINK_INPUT_PORT         "link.input.port"
#define EL_LINUX_PW_KEY_LINK_OUTPUT_NODE        "link.output.node"
#define EL_LINUX_PW_KEY_LINK_OUTPUT_PORT        "link.output.port"

struct el_linux_pw;
struct el_linux_pw_props;
struct el_linux_pw_stream;
struct el_linux_pw_object;
struct el_linux_pw_registry;
struct el_linux_pw_volume;

enum el_linux_pw_type {
    EL_LINUX_PW_OTHER,
    EL_LINUX_PW_NODE,
    EL_LINUX_PW_PORT,
    EL_LINUX_PW_LINK,
};

struct el_linux_pw_stream_config {
    const char                  *name;
    struct el_linux_pw_props    *props;
    unsigned int                rate;
    unsigned int                channels;
    int                         output;
    int                         autoconnect;
};

typedef void (*el_linux_pw_process_fn)(void *user, float *samples, unsigned long n);
typedef void (*el_linux_pw_global_fn)(void *user, uint32_t id, enum el_linux_pw_type type, const struct el_linux_pw_props *props);
typedef void (*el_linux_pw_remove_fn)(void *user, uint32_t id);
typedef void (*el_linux_pw_volume_fn)(void *user, float volume, int mute);

struct el_linux_pw          *el_linux_pw_open(const char *name);
int                         el_linux_pw_start(struct el_linux_pw *pw);
void                        el_linux_pw_stop(struct el_linux_pw *pw);
void                        el_linux_pw_close(struct el_linux_pw *pw);

struct el_linux_pw_props    *el_linux_pw_props(const char *key, ...);
const char                  *el_linux_pw_props_get(const struct el_linux_pw_props *props, const char *key);

struct el_linux_pw_stream   *el_linux_pw_stream_open(
    struct el_linux_pw *pw,
    const struct el_linux_pw_stream_config *config,
    el_linux_pw_process_fn fn,
    void *user
);
void                        el_linux_pw_stream_close(struct el_linux_pw_stream *stream);

struct el_linux_pw_object   *el_linux_pw_node_create(struct el_linux_pw *pw, struct el_linux_pw_props *props);
struct el_linux_pw_object   *el_linux_pw_link_create(struct el_linux_pw *pw, uint32_t out_port, uint32_t in_port);
void                        el_linux_pw_object_destroy(struct el_linux_pw_object *object);

struct el_linux_pw_registry *el_linux_pw_registry_open(
    struct el_linux_pw *pw,
    el_linux_pw_global_fn global,
    el_linux_pw_remove_fn remove,
    void *user
);
void                        el_linux_pw_registry_close(struct el_linux_pw_registry *registry);

struct el_linux_pw_volume   *el_linux_pw_volume_watch(
    struct el_linux_pw_registry *registry,
    uint32_t id,
    el_linux_pw_volume_fn fn,
    void *user
);
void                        el_linux_pw_volume_close(struct el_linux_pw_volume *volume);

#endif
