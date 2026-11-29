#ifndef     PLATFORM_H
#define     PLATFORM_H

#include    "types.h"

int     plat_init(const char *title,
                  int fb_w,
                  int fb_h,
                  int scale);
void    plat_shutdown(void);
void    plat_poll_input(InputState *in);
void    plat_present(const Framebuffer *fb);
u32     plat_get_ticks(void);
void    plat_delay(u32 ms);
void    plat_set_mouse_grab(int enabled);

#endif