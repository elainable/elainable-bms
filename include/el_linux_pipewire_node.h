#ifndef EL_LINUX_PIPEWIRE_NODE_H
#define EL_LINUX_PIPEWIRE_NODE_H

#include "el_linux_pipewire_helper.h"

#define EL_PIPEWIRE_SINK "elainable-bms"
#define EL_PIPEWIRE_CAPTURE "elainable-bms-apps"
#define EL_PIPEWIRE_GAME "elainable-bms-game"

void    el_linux_pipewire_capture_create(struct el_linux_pipewire_ctx *ctx, unsigned int rate, unsigned int channels);
void    el_linux_pipewire_capture_free(void);

void    el_linux_pipewire_game_create(struct el_linux_pipewire_ctx *ctx, unsigned int rate, unsigned int channels);
void    el_linux_pipewire_game_free(void);

void    el_linux_pipewire_link_init(struct el_linux_pw *pw);
void    el_linux_pipewire_link_free(void);

#endif
