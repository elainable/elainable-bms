#include "el_linux.h"
#include "el_linux_pipewire_node.h"
#include "el_audio_ring.h"
#include <spa/param/audio/format-utils.h>

static struct el_audio_ring apps;
static struct pw_stream *capture;
static struct spa_hook listener;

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

static const struct pw_stream_events events = {
    PW_VERSION_STREAM_EVENTS,
    .process = on_process,
};

void el_linux_pipewire_capture_create(struct pw_core *core, unsigned int rate, unsigned int channels)
{
    capture = pw_stream_new(core, EL_PIPEWIRE_CAPTURE,
        pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio",
            PW_KEY_MEDIA_CATEGORY, "Capture",
            PW_KEY_NODE_NAME, EL_PIPEWIRE_CAPTURE,
            PW_KEY_NODE_DESCRIPTION, "Elainable BMS Apps",
            PW_KEY_NODE_AUTOCONNECT, "false",
            NULL));

    pw_stream_add_listener(capture, &listener, &events, NULL);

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

void el_linux_pipewire_capture_free(void)
{
    if (capture)
    {
        pw_stream_destroy(capture);
        capture = NULL;
    }
}

unsigned long el_linux_pipewire_read(float *out, unsigned long n)
{
    return el_audio_ring_read(&apps, out, n);
}
