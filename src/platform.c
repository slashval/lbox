#include    "SDL.h"
#include    "types.h"
#include    <stdio.h>
#include    <stdlib.h>
#include    <string.h>
#include    "platform.h"

static SDL_Surface  *g_screen      = NULL;
static SDL_Joystick *g_joy         = NULL;
static int           g_scale       = 1;
static int           g_fb_w        = FB_WIDTH;
static int           g_fb_h        = FB_HEIGHT;
static int           g_grabbed     = 0;
static int           g_focused     = 1;
static int           g_skip_motion = 0;
static char          g_key_buf[2];

static int map_sdl_key(SDLKey sym) {

    switch (sym) {

        case    SDLK_UP:            return KEY_UP;
        case    SDLK_DOWN:          return KEY_DOWN;
        case    SDLK_LEFT:          return KEY_LEFT;
        case    SDLK_RIGHT:         return KEY_RIGHT;
        case    SDLK_a:             return KEY_A;
        case    SDLK_b:             return KEY_B;
        case    SDLK_c:             return KEY_C;
        case    SDLK_d:             return KEY_D;
        case    SDLK_e:             return KEY_E;
        case    SDLK_f:             return KEY_F;
        case    SDLK_g:             return KEY_G;
        case    SDLK_h:             return KEY_H;
        case    SDLK_i:             return KEY_I;
        case    SDLK_j:             return KEY_J;
        case    SDLK_k:             return KEY_K;
        case    SDLK_l:             return KEY_L;
        case    SDLK_m:             return KEY_M;
        case    SDLK_n:             return KEY_N;
        case    SDLK_o:             return KEY_O;
        case    SDLK_p:             return KEY_P;
        case    SDLK_q:             return KEY_Q;
        case    SDLK_r:             return KEY_R;
        case    SDLK_s:             return KEY_S;
        case    SDLK_t:             return KEY_T;
        case    SDLK_u:             return KEY_U;
        case    SDLK_v:             return KEY_V;
        case    SDLK_w:             return KEY_W;
        case    SDLK_x:             return KEY_X;
        case    SDLK_y:             return KEY_Y;
        case    SDLK_z:             return KEY_Z;
        case    SDLK_0:             return KEY_0;
        case    SDLK_1:             return KEY_1;
        case    SDLK_2:             return KEY_2;
        case    SDLK_3:             return KEY_3;
        case    SDLK_4:             return KEY_4;
        case    SDLK_5:             return KEY_5;
        case    SDLK_6:             return KEY_6;
        case    SDLK_7:             return KEY_7;
        case    SDLK_8:             return KEY_8;
        case    SDLK_9:             return KEY_9;
        case    SDLK_KP0:           return KEY_KP_0;
        case    SDLK_KP1:           return KEY_KP_1;
        case    SDLK_KP2:           return KEY_KP_2;
        case    SDLK_KP3:           return KEY_KP_3;
        case    SDLK_KP4:           return KEY_KP_4;
        case    SDLK_KP5:           return KEY_KP_5;
        case    SDLK_KP6:           return KEY_KP_6;
        case    SDLK_KP7:           return KEY_KP_7;
        case    SDLK_KP8:           return KEY_KP_8;
        case    SDLK_KP9:           return KEY_KP_9;
        case    SDLK_KP_ENTER:      return KEY_KP_ENTER;
        case    SDLK_KP_PLUS:       return KEY_KP_PLUS;
        case    SDLK_KP_MINUS:      return KEY_KP_MINUS;
        case    SDLK_KP_MULTIPLY:   return KEY_KP_MUL;
        case    SDLK_KP_DIVIDE:     return KEY_KP_DIV;
        case    SDLK_KP_PERIOD:     return KEY_KP_PERIOD;
        case    SDLK_SPACE:         return KEY_SPACE;
        case    SDLK_RETURN:        return KEY_ENTER;
        case    SDLK_TAB:           return KEY_TAB;
        case    SDLK_ESCAPE:        return KEY_ESC;
        case    SDLK_BACKSPACE:     return KEY_BACKSPACE;
        case    SDLK_CAPSLOCK:      return KEY_CAPSLOCK;
        case    SDLK_LSHIFT:        return KEY_LSHIFT;
        case    SDLK_RSHIFT:        return KEY_RSHIFT;
        case    SDLK_LCTRL:         return KEY_LCTRL;
        case    SDLK_RCTRL:         return KEY_RCTRL;
        case    SDLK_LALT:          return KEY_LALT;
        case    SDLK_RALT:          return KEY_RALT;
        case    SDLK_HOME:          return KEY_HOME;
        case    SDLK_END:           return KEY_END;
        case    SDLK_PAGEUP:        return KEY_PAGEUP;
        case    SDLK_PAGEDOWN:      return KEY_PAGEDOWN;
        case    SDLK_INSERT:        return KEY_INSERT;
        case    SDLK_DELETE:        return KEY_DELETE;
        case    SDLK_MINUS:         return KEY_MINUS;
        case    SDLK_EQUALS:        return KEY_EQUALS;
        case    SDLK_LEFTBRACKET:   return KEY_LBRACKET;
        case    SDLK_RIGHTBRACKET:  return KEY_RBRACKET;
        case    SDLK_BACKSLASH:     return KEY_BACKSLASH;
        case    SDLK_SEMICOLON:     return KEY_SEMICOLON;
        case    SDLK_QUOTE:         return KEY_APOSTROPHE;
        case    SDLK_BACKQUOTE:     return KEY_GRAVE;
        case    SDLK_COMMA:         return KEY_COMMA;
        case    SDLK_PERIOD:        return KEY_PERIOD;
        case    SDLK_SLASH:         return KEY_SLASH;
        case    SDLK_F1:            return KEY_F1;
        case    SDLK_F2:            return KEY_F2;
        case    SDLK_F3:            return KEY_F3;
        case    SDLK_F4:            return KEY_F4;
        case    SDLK_F5:            return KEY_F5;
        case    SDLK_F6:            return KEY_F6;
        case    SDLK_F7:            return KEY_F7;
        case    SDLK_F8:            return KEY_F8;
        case    SDLK_F9:            return KEY_F9;
        case    SDLK_F10:           return KEY_F10;
        case    SDLK_F11:           return KEY_F11;
        case    SDLK_F12:           return KEY_F12;

        default:                    return -1;

    }

}

static u8 map_sdl_mouse_button(u8 sdl_btn) {

    switch (sdl_btn) {

        case    SDL_BUTTON_LEFT:    return MOUSE_BTN_LEFT;
        case    SDL_BUTTON_MIDDLE:  return MOUSE_BTN_MIDDLE;
        case    SDL_BUTTON_RIGHT:   return MOUSE_BTN_RIGHT;
        case    SDL_BUTTON_X1:      return MOUSE_BTN_X1;
        case    SDL_BUTTON_X2:      return MOUSE_BTN_X2;

        default:                    return 0;

    }

}

static void clamp_mouse_fb(InputState *in, int raw_x, int raw_y) {

    int     x;
    int     y;

    in -> mouse_win_x = raw_x;
    in -> mouse_win_y = raw_y;

    x                 = raw_x / g_scale;
    y                 = raw_y / g_scale;

    if (x < 0)        { x = 0; }
    if (y < 0)        { y = 0; }
    if (x >= g_fb_w)  { x = g_fb_w - 1; }
    if (y >= g_fb_h)  { y = g_fb_h - 1; }

    in -> mouse_x     = x;
    in -> mouse_y     = y;

}

static void drain_mouse_events(void) {

    SDL_Event   ev;

    SDL_PumpEvents();

    while (SDL_PeepEvents(&ev, 1, SDL_GETEVENT, SDL_MOUSEMOTIONMASK) > 0) { }

    SDL_GetRelativeMouseState(NULL, NULL);

}

static void sync_aggregate_modifiers(InputState *in) {

    in -> keys[KEY_SHIFT]     = (u8)(in -> keys[KEY_LSHIFT]     | in -> keys[KEY_RSHIFT]);
    in -> pressed[KEY_SHIFT]  = (u8)(in -> pressed[KEY_LSHIFT]  | in -> pressed[KEY_RSHIFT]);
    in -> released[KEY_SHIFT] = (u8)(in -> released[KEY_LSHIFT] | in -> released[KEY_RSHIFT]);
    in -> repeated[KEY_SHIFT] = (u8)(in -> repeated[KEY_LSHIFT] | in -> repeated[KEY_RSHIFT]);

    in -> keys[KEY_CTRL]      = (u8)(in -> keys[KEY_LCTRL]      | in -> keys[KEY_RCTRL]);
    in -> pressed[KEY_CTRL]   = (u8)(in -> pressed[KEY_LCTRL]   | in -> pressed[KEY_RCTRL]);
    in -> released[KEY_CTRL]  = (u8)(in -> released[KEY_LCTRL]  | in -> released[KEY_RCTRL]);
    in -> repeated[KEY_CTRL]  = (u8)(in -> repeated[KEY_LCTRL]  | in -> repeated[KEY_RCTRL]);

    in -> keys[KEY_ALT]       = (u8)(in -> keys[KEY_LALT]       | in -> keys[KEY_RALT]);
    in -> pressed[KEY_ALT]    = (u8)(in -> pressed[KEY_LALT]    | in -> pressed[KEY_RALT]);
    in -> released[KEY_ALT]   = (u8)(in -> released[KEY_LALT]   | in -> released[KEY_RALT]);
    in -> repeated[KEY_ALT]   = (u8)(in -> repeated[KEY_LALT]   | in -> repeated[KEY_RALT]);

}

static void poll_joystick(InputState *in) {

    int     num_axes;
    int     num_btns;
    int     i;
    u32     prev_btns;
    u32     mask;

    if (!g_joy) {

        in -> joy_connected = 0;
        return;

    }

    SDL_JoystickUpdate();

    in -> joy_connected = 1;
    num_axes            = SDL_JoystickNumAxes(g_joy);
    num_btns            = SDL_JoystickNumButtons(g_joy);

    if (num_axes > INPUT_JOY_AXES) { num_axes = INPUT_JOY_AXES; }
    if (num_btns > 32)             { num_btns = 32; }

    for (i = 0; i < INPUT_JOY_AXES; ++i) {

        if (i < num_axes) {

            float   v = (float)SDL_JoystickGetAxis(g_joy, i) / 32768.0f;

            if (v > -0.12f && v < 0.12f) { v = 0.0f; }

            in -> joy_axes[i] = v;

        } else {

            in -> joy_axes[i] = 0.0f;

        }

    }

    prev_btns = in -> joy_buttons;
    mask      = 0u;

    for (i = 0; i < num_btns; ++i) {

        if (SDL_JoystickGetButton(g_joy, i)) { mask |= (1u << (unsigned)i); }

    }

    in -> joy_buttons = mask;
    in -> joy_pressed = mask & (~prev_btns);

}

int plat_init(const char *title, int fb_w, int fb_h, int scale) {

    int     win_w;
    int     win_h;

    if (scale < 1) { scale = 1; }

    g_scale       = scale;
    g_fb_w        = fb_w;
    g_fb_h        = fb_h;
    g_grabbed     = 0;
    g_focused     = 1;
    g_skip_motion = 0;
    g_joy         = NULL;

    win_w         = fb_w * g_scale;
    win_h         = fb_h * g_scale;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) < 0) {

        if (SDL_Init(SDL_INIT_VIDEO) < 0) {

            fprintf(stderr,
                    "SDL_Init FAILED...: %s\n",
                    SDL_GetError());

            return 0;

        }

    }

    g_screen = SDL_SetVideoMode(win_w, win_h, 32, SDL_SWSURFACE);

    if (!g_screen) {

        fprintf(stderr,
                "SDL_SetVideoMode FAILED...: %s\n",
                SDL_GetError());

        SDL_Quit();

        return 0;

    }

    SDL_EnableUNICODE(1);
    SDL_EnableKeyRepeat(300, 35);

    if (SDL_NumJoysticks() > 0) { g_joy = SDL_JoystickOpen(0); }

    SDL_WM_SetCaption(title, NULL);

    return 1;

}

void plat_shutdown(void) {

    if (g_joy) {

        SDL_JoystickClose(g_joy);
        g_joy = NULL;

    }

    if (g_screen) {

        SDL_WM_GrabInput(SDL_GRAB_OFF);
        SDL_ShowCursor(SDL_ENABLE);
        g_screen = NULL;

    }

    g_grabbed = 0;

    SDL_Quit();

}

void plat_set_title(const char *title) {

    if (g_screen && title) { SDL_WM_SetCaption(title, NULL); }

}

void plat_poll_input(InputState *in) {

    SDL_Event   ev;
    int         map;
    u8          bit;

    if (!in) { return; }

    in -> mouse_dx         = 0;
    in -> mouse_dy         = 0;
    in -> mouse_wheel      = 0;
    in -> mouse_clicked    = 0;
    in -> mouse_released   = 0;
    in -> last_key_pressed = KEY_NONE;
    in -> text_len         = 0;
    in -> text_input[0]    = '\0';

    memset(in -> pressed,  0, sizeof(in -> pressed));
    memset(in -> released, 0, sizeof(in -> released));
    memset(in -> repeated, 0, sizeof(in -> repeated));

    while (SDL_PollEvent(&ev)) {

        switch (ev.type) {

            case SDL_QUIT:

                in -> quit = 1;
                break;

            case SDL_ACTIVEEVENT:

                if (ev.active.state & SDL_APPINPUTFOCUS) {

                    if (ev.active.gain) {

                        g_focused = 1;

                        if (g_grabbed) {

                            g_skip_motion = 2;
                            drain_mouse_events();

                        }

                    } else {

                        g_focused = 0;
                        memset(in -> keys, 0, sizeof(in -> keys));

                    }

                }

                break;

            case SDL_KEYDOWN:

                map = map_sdl_key(ev.key.keysym.sym);

                if (map >= 0) {

                    in -> repeated[map] = 1;

                    if (!in -> keys[map]) {

                        in -> pressed[map]     = 1;
                        in -> last_key_pressed = map;

                    }

                    in -> keys[map] = 1;

                }

                if (ev.key.keysym.unicode >= 0x20u &&
                    ev.key.keysym.unicode <= 0x7Eu &&
                    in -> text_len < (INPUT_TEXT_MAX - 1)) {

                    in -> text_input[in -> text_len++] = (char)(ev.key.keysym.unicode & 0x7Fu);
                    in -> text_input[in -> text_len]   = '\0';

                }

                break;

            case SDL_KEYUP:

                map = map_sdl_key(ev.key.keysym.sym);

                if (map >= 0) {

                    if (in -> keys[map]) { in -> released[map] = 1; }

                    in -> keys[map] = 0;

                }

                break;

            case SDL_MOUSEMOTION:

                clamp_mouse_fb(in, (int)ev.motion.x, (int)ev.motion.y);

                if (g_grabbed && g_focused) {

                    if (g_skip_motion > 0) {

                        --g_skip_motion;

                    } else {

                        int     dx = (int)ev.motion.xrel;
                        int     dy = (int)ev.motion.yrel;

                        if (dx > -400 && dx < 400 && dy > -400 && dy < 400) {

                            in -> mouse_dx += dx;
                            in -> mouse_dy += dy;

                        }

                    }

                }

                break;

            case SDL_MOUSEBUTTONDOWN:

                clamp_mouse_fb(in, (int)ev.button.x, (int)ev.button.y);

                if (ev.button.button == SDL_BUTTON_WHEELUP) {

                    in -> mouse_wheel += 1;

                } else if (ev.button.button == SDL_BUTTON_WHEELDOWN) {

                    in -> mouse_wheel -= 1;

                } else {

                    bit = map_sdl_mouse_button(ev.button.button);

                    if (bit != 0) {

                        in -> mouse_buttons |= bit;
                        in -> mouse_clicked |= bit;

                    }

                }

                break;

            case SDL_MOUSEBUTTONUP:

                clamp_mouse_fb(in, (int)ev.button.x, (int)ev.button.y);
                bit = map_sdl_mouse_button(ev.button.button);

                if (bit != 0) {

                    if (in -> mouse_buttons & bit) { in -> mouse_released |= bit; }

                    in -> mouse_buttons &= (u8)(~bit);

                }

                break;

            default:

                break;

        }

    }

    sync_aggregate_modifiers(in);
    poll_joystick(in);

    in -> mouse_grabbed  = g_grabbed;
    in -> window_focused = g_focused;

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

    fmt    = g_screen -> format;
    rshift = fmt -> Rshift;
    gshift = fmt -> Gshift;
    bshift = fmt -> Bshift;

    rgb    = (rshift == 16 &&
              gshift == 8  &&
              bshift == 0);

    dst    = (u8 *)g_screen -> pixels;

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

                    u32     px        = src_row[x];
                    u32     converted = (((px >> 16) & 0xFFu) << rshift) |
                                        (((px >>  8) & 0xFFu) << gshift) |
                                        (( px        & 0xFFu) << bshift);

                    for (sx = 0; sx < g_scale; ++sx) { *dst_row++ = converted; }

                }

            }

        }

    }

    if (SDL_MUSTLOCK(g_screen)) { SDL_UnlockSurface(g_screen); }

    SDL_Flip(g_screen);

}

u32 plat_get_ticks(void) {

    return (u32)SDL_GetTicks();

}

void plat_delay(u32 ms) {

    SDL_Delay(ms);

}

void plat_set_mouse_grab(int enabled) {

    g_grabbed = enabled ? 1 : 0;

    if (g_grabbed) {

        SDL_ShowCursor(SDL_DISABLE);
        SDL_WM_GrabInput(SDL_GRAB_ON);
        SDL_WarpMouse((Uint16)((g_fb_w * g_scale) / 2),
                      (Uint16)((g_fb_h * g_scale) / 2));

        g_skip_motion = 2;
        drain_mouse_events();

    } else {

        g_skip_motion = 0;
        SDL_WM_GrabInput(SDL_GRAB_OFF);
        SDL_ShowCursor(SDL_ENABLE);

    }

}

int input_key_down(const InputState *in, KeyCode key) {

    if (!in || key < 0 || key >= KEY_COUNT) { return 0; }

    return in -> keys[key] ? 1 : 0;

}

int input_key_pressed(const InputState *in, KeyCode key) {

    if (!in || key < 0 || key >= KEY_COUNT) { return 0; }

    return in -> pressed[key] ? 1 : 0;

}

int input_key_released(const InputState *in, KeyCode key) {

    if (!in || key < 0 || key >= KEY_COUNT) { return 0; }

    return in -> released[key] ? 1 : 0;

}

int input_key_repeated(const InputState *in, KeyCode key) {

    if (!in || key < 0 || key >= KEY_COUNT) { return 0; }

    return in -> repeated[key] ? 1 : 0;

}

int input_mouse_down(const InputState *in, u8 button_mask) {

    if (!in) { return 0; }

    return (in -> mouse_buttons & button_mask) ? 1 : 0;

}

int input_mouse_clicked(const InputState *in, u8 button_mask) {

    if (!in) { return 0; }

    return (in -> mouse_clicked & button_mask) ? 1 : 0;

}

int input_mouse_released(const InputState *in, u8 button_mask) {

    if (!in) { return 0; }

    return (in -> mouse_released & button_mask) ? 1 : 0;

}

int input_shift(const InputState *in) {

    return input_key_down(in, KEY_SHIFT);

}

int input_ctrl(const InputState *in) {

    return input_key_down(in, KEY_CTRL);

}

int input_alt(const InputState *in) {

    return input_key_down(in, KEY_ALT);

}

const char *input_key_name(KeyCode key) {

    switch (key) {

        case    KEY_UP:         return "UP";
        case    KEY_DOWN:       return "DOWN";
        case    KEY_LEFT:       return "LEFT";
        case    KEY_RIGHT:      return "RIGHT";
        case    KEY_SPACE:      return "SPACE";
        case    KEY_ENTER:      return "ENTER";
        case    KEY_TAB:        return "TAB";
        case    KEY_ESC:        return "ESC";
        case    KEY_BACKSPACE:  return "BACKSPACE";
        case    KEY_SHIFT:
        case    KEY_LSHIFT:
        case    KEY_RSHIFT:     return "SHIFT";
        case    KEY_CTRL:
        case    KEY_LCTRL:
        case    KEY_RCTRL:      return "CTRL";
        case    KEY_ALT:
        case    KEY_LALT:
        case    KEY_RALT:       return "ALT";
        case    KEY_GRAVE:      return "GRAVE";
        case    KEY_F1:         return "F1";
        case    KEY_F2:         return "F2";
        case    KEY_F3:         return "F3";
        case    KEY_F4:         return "F4";
        case    KEY_F5:         return "F5";
        case    KEY_F6:         return "F6";
        case    KEY_F7:         return "F7";
        case    KEY_F8:         return "F8";
        case    KEY_F9:         return "F9";
        case    KEY_F10:        return "F10";
        case    KEY_F11:        return "F11";
        case    KEY_F12:        return "F12";

        default:                break;

    }

    if (key >= KEY_A && key <= KEY_Z) {

        g_key_buf[0] = (char)('A' + (key - KEY_A));
        g_key_buf[1] = '\0';

        return g_key_buf;

    }

    if (key >= KEY_0 && key <= KEY_9) {

        g_key_buf[0] = (char)('0' + (key - KEY_0));
        g_key_buf[1] = '\0';

        return g_key_buf;

    }

    return "KEY";

}
