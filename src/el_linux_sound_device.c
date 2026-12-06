#define _DEFAULT_SOURCE

#include "el_debug.h"
#include "el_linux.h"
#include "el_linux_snd.h"
#include <stdio.h>
#include <string.h>

#define DRIVER_HOPS 3

static char el_linux_sound_device_id[64] = "default";
static int el_linux_sound_device_ready = 0;

const char *el_linux_sound_device_get(void)
{
    if (!el_linux_sound_device_ready)
    {
        el_linux_sound_device_ready = 1;
#ifdef EL_ENABLE_ALSA
        char hw[64];

        if (el_linux_sound_default_hw(hw, sizeof(hw)) == 0)
        {
            strcpy(el_linux_sound_device_id, hw);
            debug_info("default sound device: %s", hw);
        }
        else
        {
            debug_warn("default hw not found, using default");
        }
#endif
    }

    return el_linux_sound_device_id;
}

int el_linux_sound_device_set(const char *id)
{
    if (!id || !id[0] || strlen(id) >= sizeof(el_linux_sound_device_id))
    {
        debug_error("set sound device: invalid id");
        return 1;
    }

    strcpy(el_linux_sound_device_id, id);
    el_linux_sound_device_ready = 1;
    debug_info("set sound device: %s", el_linux_sound_device_id);

    return 0;
}

static void device_add(const struct el_linux_snd_device *device, void *user)
{
    el_linux_sound_devices *out = user;
    struct el_linux_sound_device d;

    snprintf(d.id, sizeof(d.id), "hw:CARD=%s,DEV=%d", device->card_id, device->device);
    snprintf(d.name, sizeof(d.name), "%s - %s", device->card_name, device->pcm_name);

    debug_info("loaded sound device: %s", d.name);

    el_lib_vec_push(out, d);
}

int el_linux_sound_devices_init(el_linux_sound_devices *out)
{
    struct el_linux_sound_device def = {
        "default",
        "System default (shared)"
    };

    el_lib_vec_push(out, def);
    el_linux_snd_devices(device_add, out);

    return 0;
}

static int node_inspect(const char *node, char *card, size_t size, int *dev, int *driver)
{
    char cmd[128];
    char line[256];

    snprintf(cmd, sizeof(cmd), "wpctl inspect %s 2>/dev/null", node);

    FILE *p = popen(cmd, "r");

    if (!p)
    {
        return 1;
    }

    card[0] = '\0';
    *dev = -1;
    *driver = -1;

    while (fgets(line, sizeof(line), p))
    {
        char value[64];

        if (sscanf(line, " alsa.id = \"%63[^\"]\"", value) == 1)
        {
            snprintf(card, size, "%s", value);
        }

        sscanf(line, " alsa.device = \"%d\"", dev);
        sscanf(line, " node.driver-id = \"%d\"", driver);
    }

    pclose(p);

    return 0;
}

int el_linux_sound_default_hw(char *out, size_t size)
{
    char node[32] = "@DEFAULT_AUDIO_SINK@";
    char card[64];
    int dev;
    int driver;

    for (int hop = 0; hop < DRIVER_HOPS; hop++)
    {
        if (node_inspect(node, card, sizeof(card), &dev, &driver))
        {
            break;
        }

        if (card[0] && dev >= 0)
        {
            snprintf(out, size, "hw:CARD=%s,DEV=%d", card, dev);
            debug_info("default sound card: %s, device %d (node %s)", card, dev, node);
            return 0;
        }

        if (driver < 0)
        {
            break;
        }

        snprintf(node, sizeof(node), "%d", driver);
    }

    debug_warn("default sound card not found");

    return 1;
}

