#include "el_linux.h"
#include "el_audio_ring.h"
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>

static struct el_audio_ring ring;
static struct pw_thread_loop *loop;
static struct pw_stream *stream;

static void on_process(void *user)
{
    (void)user;

    struct pw_buffer *b = pw_stream_dequeue_buffer(stream);
    if (!b)
    {
        return;
    }

    struct spa_data *d = &b->buffer->datas[0];
    el_audio_ring_write(&ring, SPA_PTROFF(d->data, d->chunk->offset, const float), d->chunk->size / sizeof(float));

    pw_stream_queue_buffer(stream, b);
}

static const struct pw_stream_events events = {
    PW_VERSION_STREAM_EVENTS,
    .process = on_process,
};

unsigned long el_linux_pipewire_read(float *out, unsigned long n)
{
    return el_audio_ring_read(&ring, out, n);
}

int el_linux_pipewire_open(unsigned int rate, unsigned int channels)
{
    pw_init(NULL, NULL);

    loop = pw_thread_loop_new("el-pipewire", NULL);
    stream = pw_stream_new_simple(
        pw_thread_loop_get_loop(loop),
        "elainable-bms",
        pw_properties_new(
            PW_KEY_MEDIA_CLASS, "Audio/Sink",
            PW_KEY_NODE_NAME, "elainable-bms",
            PW_KEY_NODE_DESCRIPTION, "Elainable BMS",
            PW_KEY_PRIORITY_SESSION, "2000",
            NULL),
        &events,
        NULL);

    uint8_t buf[1024];
    struct spa_pod_builder builder = SPA_POD_BUILDER_INIT(buf, sizeof(buf));
    const struct spa_pod *params[1] = {
        spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat,
            &SPA_AUDIO_INFO_RAW_INIT(.format = SPA_AUDIO_FORMAT_F32, .channels = channels, .rate = rate)),
    };

    pw_stream_connect(stream, PW_DIRECTION_INPUT, PW_ID_ANY,
        PW_STREAM_FLAG_MAP_BUFFERS | PW_STREAM_FLAG_RT_PROCESS, params, 1);

    if (pw_thread_loop_start(loop) < 0)
    {
        return 1;
    }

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
    pw_stream_destroy(stream);
    pw_thread_loop_destroy(loop);
    pw_deinit();

    loop = NULL;
    stream = NULL;
}
