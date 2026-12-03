#ifndef     LBOX_EXT_H
#define     LBOX_EXT_H

#include    "types.h"
#include    <stddef.h>

#define     LBOX_MIN(a, b)          (((a) < (b)) ? (a) : (b))
#define     LBOX_MAX(a, b)          (((a) > (b)) ? (a) : (b))
#define     LBOX_CLAMP(v, lo, hi)   (((v) < (lo)) ? (lo) : (((v) > (hi)) ? (hi) : (v)))
#define     LBOX_ABS(x)             (((x) < 0) ? -(x) : (x))
#define     LBOX_SIGN(x)            (((x) > 0) - ((x) < 0))
#define     LBOX_LERP(a, b, t)      ((a) + (((b) - (a)) * (t)))
#define     LBOX_ARRAY_LEN(arr)     ((int)(sizeof(arr) / sizeof((arr)[0])))
#define     LBOX_BIT(n)             (1u << (n))
#define     LBOX_ALIGN_UP(v, a)     (((v) + ((a) - 1)) & ~((a) - 1))
#define     LBOX_UNUSED(x)          ((void)(x))
#define     LBOX_DEG2RAD(d)         ((d) * 0.01745329251994329577f)
#define     LBOX_RAD2DEG(r)         ((r) * 57.2957795130823208768f)

typedef struct {

    u8     *base;
    size_t  capacity;
    size_t  offset;

} LboxArena;

typedef struct {

    const char *ptr;
    size_t      len;

} LboxStrView;

typedef struct {

    u32     state;

} LboxRng;

typedef struct {

    u8     *data;
    size_t  size;
    size_t  capacity;

} LboxDynBuf;

int         lbox_arena_init(LboxArena *a, size_t capacity);
void        lbox_arena_free(LboxArena *a);
void        lbox_arena_reset(LboxArena *a);
size_t      lbox_arena_mark(const LboxArena *a);
void        lbox_arena_restore(LboxArena *a, size_t mark);
void       *lbox_arena_alloc(LboxArena *a, size_t size, size_t align);
void       *lbox_arena_alloc_zero(LboxArena *a, size_t size, size_t align);

LboxStrView lbox_sv_from_cstr(const char *s);
LboxStrView lbox_sv_from_parts(const char *s, size_t len);
int         lbox_sv_eq(LboxStrView a, LboxStrView b);
int         lbox_sv_eq_cstr(LboxStrView a, const char *b);
int         lbox_sv_starts_with(LboxStrView a, const char *prefix);
LboxStrView lbox_sv_trim(LboxStrView sv);
int         lbox_sv_split_next(LboxStrView *src, char delim, LboxStrView *out);

void        lbox_rng_seed(LboxRng *rng, u32 seed);
u32         lbox_rng_u32(LboxRng *rng);
int         lbox_rng_range(LboxRng *rng, int lo, int hi);
float       lbox_rng_float(LboxRng *rng);
float       lbox_rng_float_range(LboxRng *rng, float lo, float hi);

void        lbox_dbuf_init(LboxDynBuf *b);
void        lbox_dbuf_free(LboxDynBuf *b);
void        lbox_dbuf_clear(LboxDynBuf *b);
int         lbox_dbuf_reserve(LboxDynBuf *b, size_t cap);
int         lbox_dbuf_push(LboxDynBuf *b, const void *item, size_t item_size);

u32         lbox_hash_str(const char *s);
void        lbox_str_copy(char *dst, int dst_size, const char *src);
int         lbox_str_icmp(const char *a, const char *b);

#endif
