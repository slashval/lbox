#include    "draw.h"

#define     CLIP_INSIDE     0
#define     CLIP_LEFT       1
#define     CLIP_RIGHT      2
#define     CLIP_BOTTOM     4
#define     CLIP_TOP        8

static int clip_code(int x, int y, int w, int h) {

    int     code;

    code = CLIP_INSIDE;

    if (x < 0)       { code |= CLIP_LEFT;   }
    else if (x >= w) { code |= CLIP_RIGHT;  }

    if (y < 0)       { code |= CLIP_TOP;    }
    else if (y >= h) { code |= CLIP_BOTTOM; }

    return code;

}

static int clip_line_2d(int *x0, int *y0, int *x1, int *y1, int w, int h) {

    int     c0;
    int     c1;
    int     out;
    int     x;
    int     y;

    c0 = clip_code(*x0, *y0, w, h);
    c1 = clip_code(*x1, *y1, w, h);

    for (;;) {

        if ((c0 | c1) == 0) { return 1; }

        if ((c0 & c1) != 0) { return 0; }

        out = c0 ? c0 : c1;
        x   = 0;
        y   = 0;

        if (out & CLIP_TOP) {

            x = *x0 + ((*x1 - *x0) * (0 - *y0)) / (*y1 - *y0);
            y = 0;

        } else if (out & CLIP_BOTTOM) {

            x = *x0 + ((*x1 - *x0) * ((h - 1) - *y0)) / (*y1 - *y0);
            y = h - 1;

        } else if (out & CLIP_RIGHT) {

            y = *y0 + ((*y1 - *y0) * ((w - 1) - *x0)) / (*x1 - *x0);
            x = w - 1;

        } else if (out & CLIP_LEFT) {

            y = *y0 + ((*y1 - *y0) * (0 - *x0)) / (*x1 - *x0);
            x = 0;

        }

        if (out == c0) {

            *x0 = x;
            *y0 = y;
            c0  = clip_code(*x0, *y0, w, h);

        } else {

            *x1 = x;
            *y1 = y;
            c1  = clip_code(*x1, *y1, w, h);

        }

    }

}

void fb_clear(Framebuffer *fb, u32 color) {

    int     i;
    int     count;
    u32    *dst;

    if (!fb || !fb -> pixels) { return; }

    count = fb -> width * fb -> height;
    dst   = fb -> pixels;

    for (i = 0; i < count; ++i) { dst[i] = color; }

}

void fb_pixel(Framebuffer *fb, int x, int y, u32 color) {

    if (!fb || !fb -> pixels) { return; }

    if (x < 0 || x >= fb -> width || y < 0 || y >= fb -> height) { return; }

    fb -> pixels[(y * fb -> width) + x] = color;

}

void fb_line(Framebuffer *fb, int x0, int y0, int x1, int y1, u32 color) {

    int     dx;
    int     dy;
    int     sx;
    int     sy;
    int     err;
    int     e2;

    if (!fb || !fb -> pixels) { return; }

    if (!clip_line_2d(&x0, &y0, &x1, &y1, fb -> width, fb -> height)) { return; }

    dx  = x1 - x0;
    dy  = y1 - y0;
    sx  = (dx < 0) ? -1 : 1;
    sy  = (dy < 0) ? -1 : 1;

    if (dx < 0) { dx = -dx; }
    if (dy < 0) { dy = -dy; }

    err = dx - dy;

    for (;;) {

        fb -> pixels[(y0 * fb -> width) + x0] = color;

        if (x0 == x1 && y0 == y1) { break; }

        e2 = err * 2;

        if (e2 > -dy) {

            err -= dy;
            x0  += sx;

        }

        if (e2 < dx) {

            err += dx;
            y0  += sy;

        }

    }

}