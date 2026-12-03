#ifndef     TYPES_H
#define     TYPES_H

#ifndef     LBOX_DEV
#define     LBOX_DEV        0
#endif

typedef unsigned char       u8;
typedef signed char         s8;
typedef unsigned short      u16;
typedef signed short        s16;
typedef unsigned int        u32;
typedef signed int          s32;
typedef signed int          b32;

typedef char assert_u8_size  [sizeof(u8)  == 1 ? 1 : -1];
typedef char assert_u16_size [sizeof(u16) == 2 ? 1 : -1];
typedef char assert_u32_size [sizeof(u32) == 4 ? 1 : -1];

#define     FB_WIDTH        640
#define     FB_HEIGHT       480
#define     WIN_SCALE       2

#define     PACK_RGB(r, g, b) \
    ((((u32)(r) & 0xFFu) << 16) | (((u32)(g) & 0xFFu) << 8) | ((u32)(b) & 0xFFu))

typedef struct {

    int     width;
    int     height;
    u32    *pixels;

} Framebuffer;

#define     MOUSE_BTN_LEFT      (1u << 0)
#define     MOUSE_BTN_MIDDLE    (1u << 1)
#define     MOUSE_BTN_RIGHT     (1u << 2)
#define     MOUSE_BTN_X1        (1u << 3)
#define     MOUSE_BTN_X2        (1u << 4)

#define     INPUT_TEXT_MAX      32
#define     INPUT_JOY_AXES      4

typedef enum {

    KEY_NONE = 0,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_A,
    KEY_B,
    KEY_C,
    KEY_D,
    KEY_E,
    KEY_F,
    KEY_G,
    KEY_H,
    KEY_I,
    KEY_J,
    KEY_K,
    KEY_L,
    KEY_M,
    KEY_N,
    KEY_O,
    KEY_P,
    KEY_Q,
    KEY_R,
    KEY_S,
    KEY_T,
    KEY_U,
    KEY_V,
    KEY_W,
    KEY_X,
    KEY_Y,
    KEY_Z,
    KEY_0,
    KEY_1,
    KEY_2,
    KEY_3,
    KEY_4,
    KEY_5,
    KEY_6,
    KEY_7,
    KEY_8,
    KEY_9,
    KEY_KP_0,
    KEY_KP_1,
    KEY_KP_2,
    KEY_KP_3,
    KEY_KP_4,
    KEY_KP_5,
    KEY_KP_6,
    KEY_KP_7,
    KEY_KP_8,
    KEY_KP_9,
    KEY_KP_ENTER,
    KEY_KP_PLUS,
    KEY_KP_MINUS,
    KEY_KP_MUL,
    KEY_KP_DIV,
    KEY_KP_PERIOD,
    KEY_SPACE,
    KEY_ENTER,
    KEY_TAB,
    KEY_ESC,
    KEY_BACKSPACE,
    KEY_CAPSLOCK,
    KEY_LSHIFT,
    KEY_RSHIFT,
    KEY_LCTRL,
    KEY_RCTRL,
    KEY_LALT,
    KEY_RALT,
    KEY_SHIFT,
    KEY_CTRL,
    KEY_ALT,
    KEY_HOME,
    KEY_END,
    KEY_PAGEUP,
    KEY_PAGEDOWN,
    KEY_INSERT,
    KEY_DELETE,
    KEY_MINUS,
    KEY_EQUALS,
    KEY_LBRACKET,
    KEY_RBRACKET,
    KEY_BACKSLASH,
    KEY_SEMICOLON,
    KEY_APOSTROPHE,
    KEY_GRAVE,
    KEY_COMMA,
    KEY_PERIOD,
    KEY_SLASH,
    KEY_F1,
    KEY_F2,
    KEY_F3,
    KEY_F4,
    KEY_F5,
    KEY_F6,
    KEY_F7,
    KEY_F8,
    KEY_F9,
    KEY_F10,
    KEY_F11,
    KEY_F12,
    KEY_COUNT

} KeyCode;

typedef struct {

    u8      keys[KEY_COUNT];
    u8      pressed[KEY_COUNT];
    u8      released[KEY_COUNT];
    u8      repeated[KEY_COUNT];
    int     last_key_pressed;
    int     mouse_dx;
    int     mouse_dy;
    int     mouse_x;
    int     mouse_y;
    int     mouse_win_x;
    int     mouse_win_y;
    int     mouse_wheel;
    u8      mouse_buttons;
    u8      mouse_clicked;
    u8      mouse_released;
    int     mouse_grabbed;
    int     window_focused;
    char    text_input[INPUT_TEXT_MAX];
    int     text_len;
    float   joy_axes[INPUT_JOY_AXES];
    u32     joy_buttons;
    u32     joy_pressed;
    int     joy_connected;
    int     quit;

} InputState;

#endif
