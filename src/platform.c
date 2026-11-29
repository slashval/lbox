#include    "SDL.h"
#include    "types.h"
#include    <stdio.h>
#include    <stdlib.h>
#include    "platform.h"

static      SDL_Surface *g_screen = NULL;
static int  g_scale = 1;

static int map_sdl_key(SDLKey sym) {

    switch (sym) {

        case    SDLK_UP:        return KEY_UP;
        case    SDLK_DOWN:      return KEY_DOWN;
        case    SDLK_LEFT:      return KEY_LEFT;
        case    SDLK_RIGHT:     return KEY_RIGHT;
        case    SDLK_w:         return KEY_W;
        case    SDLK_a:         return KEY_A;
        case    SDLK_s:         return KEY_S;
        case    SDLK_d:         return KEY_D;
        case    SDLK_SPACE:     return KEY_SPACE;
        case    SDLK_LSHIFT:
        case    SDLK_RSHIFT:    return KEY_SHIFT;
        case    SDLK_ESCAPE:    return KEY_ESC;

        default:                return -1;

    }

}

int plat_init(const char *title, int fb_w, int fb_h, int scale) {

    int     win_w;
    int     win_h;

    if (scale < 1) {

        scale = 1;

    }

    g_scale =   scale;

    win_w =     fb_w * g_scale;
    win_h =     fb_h * g_scale;

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {

        fprintf(stderr,
                "SDL_Init FAILED...: %s\n",
                SDL_GetError());

        return 0;

    }

    g_screen = SDL_SetVideoMode(win_w, win_h, 32, SDL_SWSURFACE);

    if (!g_screen) {

        fprintf(stderr,
                "SDL_SetVideoMode FAILED...: %s\n",
                SDL_GetError());

        SDL_Quit();

        return 0;

    }

    SDL_WM_SetCaption(title, NULL);

    return 1;

}

void plat_shutdown(void) {

    if (g_screen) {

        SDL_WM_GrabInput(SDL_GRAB_OFF);
        SDL_ShowCursor(SDL_ENABLE);
        g_screen = NULL;

    }

    SDL_Quit();

}

void plat_poll_input(InputState *in) {

    SDL_Event   ev;
    int         map;

    in -> mouse_dx = 0;
    in -> mouse_dy = 0;

    while (SDL_PollEvent(&ev)) {

        switch (ev.type) {

            case SDL_QUIT:

                in -> quit = 1;
                break;

            case SDL_KEYDOWN:

                map = map_sdl_key(ev.key.keysym.sym);

                if (map >= 0) {

                    in -> keys[map] = 1;

                }

                if (ev.key.keysym.sym == SDLK_ESCAPE) {

                    in -> quit = 1;

                }

                break;

            case SDL_KEYUP:

                map = map_sdl_key(ev.key.keysym.sym);

                if (map >= 0) {

                    in -> keys[map] = 0;

                }

                break;

            case SDL_MOUSEMOTION:

                in -> mouse_dx += ev.motion.xrel;
                in -> mouse_dy += ev.motion.yrel;

                break;

            default:

                break;

        }

    }

}

void plat_present(const Framebuffer *fb) {

    SDL_PixelFormat   *fmt;
    u8                *dst;
    int                y;
    int                x;
    int                sy;
    int                sx;
    int                rgb;
    u8                 rshift;
    u8                 gshift;
    u8                 bshift;

    if (!g_screen || !fb || !fb -> pixels) { return; }

    if (SDL_MUSTLOCK(g_screen)) {

        if (SDL_LockSurface(g_screen) < 0) { return; }

    }

    fmt    =   g_screen -> format;
    rshift =   fmt      -> Rshift;
    gshift =   fmt      -> Gshift;
    bshift =   fmt      -> Bshift;

    rgb    =  (rshift == 16 &&
               gshift == 8  &&
               bshift == 0);

    dst    =  (u8 *)g_screen -> pixels;

    for (y = 0; y < fb -> height; ++y) {

        const u32 *src_row = fb -> pixels + (y * fb -> width);

        for (sy = 0; sy < g_scale; ++sy) {

            u32 *dst_row = (u32 *)(dst + ((y * g_scale + sy) * g_screen -> pitch));

            if (rgb) {

                for (x = 0; x < fb -> width; ++x) {

                    u32 px = src_row[x];

                    for (sx = 0; sx < g_scale; ++sx) { *dst_row++ = px; }

                }

            } else {

                for (x = 0; x < fb -> width; ++x) {

                    u32 px          = src_row[x];
                    u32 converted   = (((px >> 16) & 0xFFu)   << rshift) |
                                      (((px >>  8) & 0xFFu)   << gshift) |
                                      (( px        & 0xFFu)   << bshift);

                    for (sx = 0; sx < g_scale; ++sx) {

                        *dst_row++   = converted;

                    }

                }

            }

        }

    }

    if (SDL_MUSTLOCK(g_screen)) {

        SDL_UnlockSurface(g_screen);

    }

    SDL_Flip(g_screen);

}

u32 plat_get_ticks(void) {

    return (u32)SDL_GetTicks();

}

void plat_delay(u32 ms) {

    SDL_Delay(ms);

}

void plat_set_mouse_grab(int enabled) {

    if (enabled) {

        SDL_WM_GrabInput(SDL_GRAB_ON);
        SDL_ShowCursor(SDL_DISABLE);

    } else {

        SDL_WM_GrabInput(SDL_GRAB_OFF);
        SDL_ShowCursor(SDL_ENABLE);

    }

}