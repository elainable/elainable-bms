#include "el_linux.h"
#include "el_linux_pipewire_node.h"
#include "el_linux_pw.h"

static struct el_sys_audio_ring apps;
static struct el_linux_pipewire_stream capture;

void el_linux_pipewire_capture_create(struct el_linux_pipewire_ctx *ctx, unsigned int rate, unsigned int channels)
{
    struct el_linux_pipewire_stream_config config = {
        .name = EL_PIPEWIRE_CAPTURE,
        .props = el_linux_pw_props(
            EL_LINUX_PW_KEY_MEDIA_TYPE,       "Audio",
            EL_LINUX_PW_KEY_MEDIA_CATEGORY,   "Capture",
            EL_LINUX_PW_KEY_NODE_NAME,        EL_PIPEWIRE_CAPTURE,
            EL_LINUX_PW_KEY_NODE_DESCRIPTION, "Elainable BMS Apps",
            EL_LINUX_PW_KEY_NODE_AUTOCONNECT, "false",
            NULL),
        .ring = &apps,
        .rate = rate,
        .channels = channels,
    };

    el_linux_pipewire_stream_open(&capture, ctx, &config);
}

void el_linux_pipewire_capture_free(void)
{
    el_linux_pipewire_stream_close(&capture);
}

unsigned long el_linux_pipewire_read(float *out, unsigned long n)
{
    return el_sys_audio_ring_read(&apps, out, n);
}
