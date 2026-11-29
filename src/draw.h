#ifndef     DRAW_H
#define     DRAW_H

#include    "types.h"

void    fb_clear(Framebuffer *fb, u32 color);
void    fb_pixel(Framebuffer *fb, int x, int y, u32 color);
void    fb_line(Framebuffer *fb,
                int x0,
                int y0,
                int x1,
                int y1,
                u32 color);

#endif