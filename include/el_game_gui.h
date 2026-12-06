// made by Claude

#ifndef EL_GAME_GUI_H
#define EL_GAME_GUI_H

#include <raylib.h>
#include <stdint.h>

#define EL_GAME_GUI_LANES 8

enum {
    EL_GAME_GUI_QUIT,
    EL_GAME_GUI_CONTINUE,
    EL_GAME_GUI_BACK,
};

struct el_bms;

void    el_game_gui_init(void);
void    el_game_gui_free(void);
void    el_game_gui_fullscreen(void);
int     el_game_gui_is_fullscreen(void);
void    el_game_gui_chart(const struct el_bms *bms, int rate);
int     el_game_gui_begin(void);
void    el_game_gui_end(void);
int     el_game_gui_frame(int64_t now);
int     el_game_gui_loading(float progress, const char *title);
void    el_game_gui_lane(int lane, int pressed);
void    el_game_gui_speed(int speed);
void    el_game_gui_display(int fps, int sharp, int fps_shown);
void    el_game_gui_skin_apply(void);
void    el_game_gui_text(const char *text, int x, int y, int size, Color color);
int     el_game_gui_text_width(const char *text, int size);
void    el_game_gui_text_prepare(const char *text);
Vector2 el_game_gui_mouse(void);
Color   el_game_gui_judge_color(int judge);
int     el_game_gui_skin_image(int file, Rectangle dst, Color tint);
void    el_game_gui_clip(Rectangle r);
void    el_game_gui_unclip(void);
int     el_game_gui_speed_get(void);

#endif
