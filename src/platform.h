#ifndef     PLATFORM_H
#define     PLATFORM_H

#include    "types.h"

int         plat_init(const char *title,
                      int fb_w,
                      int fb_h,
                      int scale);
void        plat_shutdown(void);
void        plat_set_title(const char *title);
void        plat_poll_input(InputState *in);
void        plat_present(const Framebuffer *fb);
u32         plat_get_ticks(void);
void        plat_delay(u32 ms);
void        plat_set_mouse_grab(int enabled);

int         input_key_down(const InputState *in, KeyCode key);
int         input_key_pressed(const InputState *in, KeyCode key);
int         input_key_released(const InputState *in, KeyCode key);
int         input_key_repeated(const InputState *in, KeyCode key);
int         input_mouse_down(const InputState *in, u8 button_mask);
int         input_mouse_clicked(const InputState *in, u8 button_mask);
int         input_mouse_released(const InputState *in, u8 button_mask);
int         input_shift(const InputState *in);
int         input_ctrl(const InputState *in);
int         input_alt(const InputState *in);
const char *input_key_name(KeyCode key);

#endif
