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
void    fb_rect(Framebuffer *fb,
                int x,
                int y,
                int w,
                int h,
                u32 color);
void    fb_rect_dim(Framebuffer *fb,
                    int x,
                    int y,
                    int w,
                    int h,
                    int shift);
void    fb_rect_outline(Framebuffer *fb,
                        int x,
                        int y,
                        int w,
                        int h,
                        u32 color);
void    fb_circle(Framebuffer *fb,
                  int cx,
                  int cy,
                  int radius,
                  u32 color);
void    fb_char(Framebuffer *fb,
                int x,
                int y,
                char c,
                u32 color);
void    fb_text(Framebuffer *fb,
                int x,
                int y,
                const char *str,
                u32 color);
void    fb_text_scaled(Framebuffer *fb,
                       int x,
                       int y,
                       int scale,
                       const char *str,
                       u32 color);

#endif
