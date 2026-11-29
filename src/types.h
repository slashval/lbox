#ifndef     TYPES_H
#define     TYPES_H

typedef unsigned char       u8;
typedef signed char         s8;
typedef unsigned short      u16;
typedef signed short        s16;
typedef unsigned int        u32;
typedef signed int          s32;

typedef char assert_u8_size  [sizeof(u8)  == 1 ? 1 : -1];
typedef char assert_u16_size [sizeof(u16) == 2 ? 1 : -1];
typedef char assert_u32_size [sizeof(u32) == 4 ? 1 : -1];

#define     FB_WIDTH        320
#define     FB_HEIGHT       240
#define     WIN_SCALE       3

#define     PACK_RGB(r, g, b) \
    ((((u32)(r) & 0xFFu) << 16) | (((u32)(g) & 0xFFu) << 8) | ((u32) (b) & 0xFFu))

typedef struct {

    int width;
    int height;
    u32 *pixels;

} Framebuffer;

typedef enum {

    KEY_UP = 0,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_W,
    KEY_A,
    KEY_S,
    KEY_D,
    KEY_SPACE,
    KEY_SHIFT,
    KEY_ESC,
    KEY_COUNT

} KeyCode;

typedef struct {
 
    u8  keys[KEY_COUNT];
    int mouse_dx;
    int mouse_dy;
    int quit;

} InputState;

#endif /* TYPES_H */