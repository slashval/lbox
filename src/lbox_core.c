#include    "lbox_ext.h"
#include    <ctype.h>
#include    <stdlib.h>
#include    <string.h>

int lbox_arena_init(LboxArena *a, size_t capacity) {

    if (!a || capacity == 0) { return 0; }

    a -> base = (u8 *)malloc(capacity);

    if (!a -> base) {

        a -> capacity = 0;
        a -> offset   = 0;

        return 0;

    }

    a -> capacity = capacity;
    a -> offset   = 0;

    return 1;

}

void lbox_arena_free(LboxArena *a) {

    if (!a) { return; }

    if (a -> base) {

        free(a -> base);
        a -> base = NULL;

    }

    a -> capacity = 0;
    a -> offset   = 0;

}

void lbox_arena_reset(LboxArena *a) {

    if (a) { a -> offset = 0; }

}

size_t lbox_arena_mark(const LboxArena *a) {

    return a ? a -> offset : 0;

}

void lbox_arena_restore(LboxArena *a, size_t mark) {

    if (!a) { return; }

    if (mark <= a -> capacity) { a -> offset = mark; }

}

void *lbox_arena_alloc(LboxArena *a, size_t size, size_t align) {

    size_t  aligned;
    void   *ptr;

    if (!a || !a -> base || size == 0) { return NULL; }

    if (align < 1) { align = sizeof(void *); }

    aligned = (a -> offset + (align - 1)) & ~(align - 1);

    if (aligned + size > a -> capacity) { return NULL; }

    ptr         = a -> base + aligned;
    a -> offset = aligned + size;

    return ptr;

}

void *lbox_arena_alloc_zero(LboxArena *a, size_t size, size_t align) {

    void   *ptr;

    ptr = lbox_arena_alloc(a, size, align);

    if (ptr) { memset(ptr, 0, size); }

    return ptr;

}

LboxStrView lbox_sv_from_cstr(const char *s) {

    LboxStrView     sv;

    sv.ptr = s;
    sv.len = s ? strlen(s) : 0;

    return sv;

}

LboxStrView lbox_sv_from_parts(const char *s, size_t len) {

    LboxStrView     sv;

    sv.ptr = s;
    sv.len = s ? len : 0;

    return sv;

}

int lbox_sv_eq(LboxStrView a, LboxStrView b) {

    if (a.len != b.len) { return 0; }
    if (a.len == 0)     { return 1; }

    return memcmp(a.ptr, b.ptr, a.len) == 0;

}

int lbox_sv_eq_cstr(LboxStrView a, const char *b) {

    return lbox_sv_eq(a, lbox_sv_from_cstr(b));

}

int lbox_sv_starts_with(LboxStrView a, const char *prefix) {

    size_t  plen;

    if (!prefix) { return 0; }

    plen = strlen(prefix);

    if (a.len < plen) { return 0; }

    return memcmp(a.ptr, prefix, plen) == 0;

}

LboxStrView lbox_sv_trim(LboxStrView sv) {

    while (sv.len > 0 && isspace((unsigned char)sv.ptr[0])) {

        ++sv.ptr;
        --sv.len;

    }

    while (sv.len > 0 && isspace((unsigned char)sv.ptr[sv.len - 1])) {

        --sv.len;

    }

    return sv;

}

int lbox_sv_split_next(LboxStrView *src, char delim, LboxStrView *out) {

    size_t  i;

    if (!src || !out || src -> len == 0) { return 0; }

    for (i = 0; i < src -> len; ++i) {

        if (src -> ptr[i] == delim) {

            out -> ptr  = src -> ptr;
            out -> len  = i;
            src -> ptr += i + 1;
            src -> len -= i + 1;

            return 1;

        }

    }

    out -> ptr = src -> ptr;
    out -> len = src -> len;
    src -> ptr += src -> len;
    src -> len  = 0;

    return 1;

}

void lbox_rng_seed(LboxRng *rng, u32 seed) {

    if (!rng) { return; }

    rng -> state = (seed != 0u) ? seed : 0x6D2B79F5u;

}

u32 lbox_rng_u32(LboxRng *rng) {

    u32     x;

    if (!rng) { return 0u; }

    x = rng -> state;

    if (x == 0u) { x = 0x6D2B79F5u; }

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;

    rng -> state = x;

    return x;

}

int lbox_rng_range(LboxRng *rng, int lo, int hi) {

    u32     span;

    if (hi <= lo) { return lo; }

    span = (u32)(hi - lo + 1);

    return lo + (int)(lbox_rng_u32(rng) % span);

}

float lbox_rng_float(LboxRng *rng) {

    return (float)(lbox_rng_u32(rng) & 0x00FFFFFFu) / 16777216.0f;

}

float lbox_rng_float_range(LboxRng *rng, float lo, float hi) {

    return lo + ((hi - lo) * lbox_rng_float(rng));

}

void lbox_dbuf_init(LboxDynBuf *b) {

    if (!b) { return; }

    b -> data     = NULL;
    b -> size     = 0;
    b -> capacity = 0;

}

void lbox_dbuf_free(LboxDynBuf *b) {

    if (!b) { return; }

    if (b -> data) {

        free(b -> data);
        b -> data = NULL;

    }

    b -> size     = 0;
    b -> capacity = 0;

}

void lbox_dbuf_clear(LboxDynBuf *b) {

    if (b) { b -> size = 0; }

}

int lbox_dbuf_reserve(LboxDynBuf *b, size_t cap) {

    size_t  new_cap;
    u8     *mem;

    if (!b) { return 0; }

    if (cap <= b -> capacity) { return 1; }

    new_cap = (b -> capacity > 0) ? b -> capacity : 256;

    while (new_cap < cap) { new_cap *= 2; }

    mem = (u8 *)realloc(b -> data, new_cap);

    if (!mem) { return 0; }

    b -> data     = mem;
    b -> capacity = new_cap;

    return 1;

}

int lbox_dbuf_push(LboxDynBuf *b, const void *item, size_t item_size) {

    if (!b || !item || item_size == 0) { return 0; }

    if (!lbox_dbuf_reserve(b, b -> size + item_size)) { return 0; }

    memcpy(b -> data + b -> size, item, item_size);
    b -> size += item_size;

    return 1;

}

u32 lbox_hash_str(const char *s) {

    u32     h;

    h = 2166136261u;

    if (!s) { return h; }

    while (*s) {

        h ^= (u32)(unsigned char)(*s);
        h *= 16777619u;
        ++s;

    }

    return h;

}

void lbox_str_copy(char *dst, int dst_size, const char *src) {

    int     i;

    if (!dst || dst_size <= 0) { return; }

    if (!src) {

        dst[0] = '\0';

        return;

    }

    for (i = 0; i + 1 < dst_size && src[i] != '\0'; ++i) { dst[i] = src[i]; }

    dst[i] = '\0';

}

int lbox_str_icmp(const char *a, const char *b) {

    if (!a || !b) { return (a == b) ? 0 : (a ? 1 : -1); }

    while (*a && *b) {

        int     ca = tolower((unsigned char)*a);
        int     cb = tolower((unsigned char)*b);

        if (ca != cb) { return ca - cb; }

        ++a;
        ++b;

    }

    return tolower((unsigned char)*a) - tolower((unsigned char)*b);

}
