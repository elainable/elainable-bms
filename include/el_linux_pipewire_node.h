#ifndef EL_LINUX_PIPEWIRE_NODE_H
#define EL_LINUX_PIPEWIRE_NODE_H

#include <pipewire/pipewire.h>

#define EL_PIPEWIRE_SINK "elainable-bms"
#define EL_PIPEWIRE_CAPTURE "elainable-bms-apps"
#define EL_PIPEWIRE_GAME "elainable-bms-game"

void    el_linux_pipewire_capture_create(struct pw_core *core, unsigned int rate, unsigned int channels);
void    el_linux_pipewire_capture_free(void);

void    el_linux_pipewire_game_create(struct pw_core *core, unsigned int rate, unsigned int channels);
void    el_linux_pipewire_game_free(void);

void    el_linux_pipewire_link_init(struct pw_core *core);
void    el_linux_pipewire_link_free(void);

#endif
