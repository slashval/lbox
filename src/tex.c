#include    "tex.h"
#include    <math.h>
#include    <stdio.h>
#include    <stdlib.h>
#include    <string.h>

static u32 read_u32_le(const u8 *p) {

    return ((u32)p[0])       |
           ((u32)p[1] <<  8) |
           ((u32)p[2] << 16) |
           ((u32)p[3] << 24);

}

static s32 read_s32_le(const u8 *p) {

    return (s32)read_u32_le(p);

}

static u16 read_u16_le(const u8 *p) {

    return (u16)(((u16)p[0]) | ((u16)p[1] << 8));

}

static int clamp_byte(int v) {

    if (v < 0)   { return 0; }
    if (v > 255) { return 255; }

    return v;

}

static u32 scale_rgb(u32 col, int delta) {

    int     r;
    int     g;
    int     b;

    r = clamp_byte((int)((col >> 16) & 0xFFu) + delta);
    g = clamp_byte((int)((col >>  8) & 0xFFu) + delta);
    b = clamp_byte((int)( col        & 0xFFu) + delta);

    return PACK_RGB(r, g, b);

}

static int wrap_coord(int v, int dim, int is_pot) {

    if (is_pot) { return v & (dim - 1); }

    v %= dim;

    if (v < 0) { v += dim; }

    return v;

}

static float tex_luma(u32 c) {

    int     r = (int)((c >> 16) & 0xFFu);
    int     g = (int)((c >>  8) & 0xFFu);
    int     b = (int)( c        & 0xFFu);

    return ((float)r * 0.299f + (float)g * 0.587f + (float)b * 0.114f) / 255.0f;

}

static int tex_alloc_base(Texture *tex, int w, int h) {

    if (!tex || w <= 0 || h <= 0) { return 0; }

    memset(tex, 0, sizeof(*tex));

    tex -> width  = w;
    tex -> height = h;
    tex -> pot_w  = ((w & (w - 1)) == 0);
    tex -> pot_h  = ((h & (h - 1)) == 0);
    tex -> pixels = (u32 *)malloc((size_t)(w * h) * sizeof(u32));

    if (!tex -> pixels) { return 0; }

    return 1;

}

void tex_build_maps(Texture *tex, float bump_strength, float spec_bias) {

    int     w;
    int     h;
    int     y;
    int     x;

    if (!tex || !tex -> pixels || tex -> width <= 0 || tex -> height <= 0) { return; }

    w = tex -> width;
    h = tex -> height;

    if (!tex -> normals) {

        tex -> normals = (s8 *)malloc((size_t)(w * h * 3));

    }

    if (!tex -> spec_map) {

        tex -> spec_map = (u8 *)malloc((size_t)(w * h));

    }

    if (!tex -> normals || !tex -> spec_map) { return; }

    for (y = 0; y < h; ++y) {

        int     ym = wrap_coord(y - 1, h, tex -> pot_h);
        int     yp = wrap_coord(y + 1, h, tex -> pot_h);

        for (x = 0; x < w; ++x) {

            int     xm  = wrap_coord(x - 1, w, tex -> pot_w);
            int     xp  = wrap_coord(x + 1, w, tex -> pot_w);
            float   hl  = tex_luma(tex -> pixels[(y  * w) + xm]);
            float   hr  = tex_luma(tex -> pixels[(y  * w) + xp]);
            float   hu  = tex_luma(tex -> pixels[(ym * w) + x ]);
            float   hd  = tex_luma(tex -> pixels[(yp * w) + x ]);
            float   hc  = tex_luma(tex -> pixels[(y  * w) + x ]);
            float   gh  = hl - hr;
            float   gv  = hu - hd;
            float   dx;
            float   dy;
            float   dz  = 1.0f;
            float   inv;
            int     idx = (y * w) + x;
            int     sp;

            if (gh > -0.055f && gh < 0.055f) { gh = 0.0f; }
            if (gv > -0.055f && gv < 0.055f) { gv = 0.0f; }

            dx  = gh * bump_strength;
            dy  = gv * bump_strength;
            inv = 1.0f / (float)sqrt((double)((dx * dx) + (dy * dy) + (dz * dz)));

            tex -> normals[(idx * 3) + 0] = (s8)(dx * inv * 127.0f);
            tex -> normals[(idx * 3) + 1] = (s8)(dy * inv * 127.0f);
            tex -> normals[(idx * 3) + 2] = (s8)(dz * inv * 127.0f);

            sp = (int)((hc * 0.65f + spec_bias) * 255.0f);
            tex -> spec_map[idx] = (u8)clamp_byte(sp);

        }

    }

}

int tex_make_brick(Texture *tex, int size) {

    int     y;
    int     x;

    if (!tex_alloc_base(tex, size, size)) { return 0; }

    for (y = 0; y < size; ++y) {

        float   vf     = ((float)y / (float)size) * 4.0f;
        int     row_id = (int)vf;
        float   fy     = vf - (float)row_id;
        float   offset = (row_id & 1) ? 0.5f : 0.0f;

        for (x = 0; x < size; ++x) {

            float   uf      = (((float)x / (float)size) * 2.0f) + offset;
            int     col_id  = (int)uf;
            float   fx      = uf - (float)col_id;
            int     grain   = (((x * 13) ^ (y * 29) ^ ((x >> 1) * 7)) & 15) - 7;
            int     tone    = ((col_id * 11 + row_id * 17) & 15) - 7;
            u32     col;

            if (fy < 0.11f || fx < 0.06f) {

                col = PACK_RGB(60 + (grain / 2), 56 + (grain / 2), 52 + (grain / 2));

            } else {

                int     bevel = 0;

                if (fy < 0.18f || fx < 0.10f)      { bevel = 14; }
                else if (fy > 0.90f || fx > 0.94f) { bevel = -14; }

                col = PACK_RGB(clamp_byte(138 + tone + grain + bevel),
                               clamp_byte(70 + (tone / 2) + (grain / 2) + bevel),
                               clamp_byte(48 + (tone / 2) + (grain / 2) + (bevel / 2)));

            }

            tex -> pixels[(y * size) + x] = col;

        }

    }

    tex_build_maps(tex, 4.0f, 0.10f);

    return 1;

}

int tex_make_checker(Texture *tex, int size, u32 c0, u32 c1) {

    int     y;
    int     x;
    int     step;

    if (!tex_alloc_base(tex, size, size)) { return 0; }

    step = (size >= 16) ? (size / 4) : 4;

    for (y = 0; y < size; ++y) {

        for (x = 0; x < size; ++x) {

            int     tx    = x / step;
            int     ty    = y / step;
            int     mx    = x % step;
            int     my    = y % step;
            int     tile  = (tx ^ ty) & 1;
            u32     base  = tile ? c1 : c0;
            int     delta = 0;

            if (mx == 0 || my == 0)                   { delta = -24; }
            else if (mx == 1 || my == 1)              { delta = 10; }
            else if (mx == step - 1 || my == step - 1) { delta = -10; }

            tex -> pixels[(y * size) + x] = scale_rgb(base, delta);

        }

    }

    tex_build_maps(tex, 2.4f, 0.34f);

    return 1;

}

int tex_make_stone(Texture *tex, int size, u32 base_col) {

    int     y;
    int     x;
    int     half;

    if (!tex_alloc_base(tex, size, size)) { return 0; }

    half = (size >= 8) ? (size / 2) : 4;

    for (y = 0; y < size; ++y) {

        int     row_id = y / half;
        int     by     = y % half;
        int     shift  = (row_id & 1) ? (half / 2) : 0;

        for (x = 0; x < size; ++x) {

            int     bx    = (x + shift) % half;
            int     cid   = (x + shift) / half;
            int     fine  = (((x * 37) ^ (y * 83)) & 15) - 7;
            int     blot  = ((((x >> 2) * 19) ^ ((y >> 2) * 41) ^ (cid * 13)) & 15) - 8;
            int     delta = (fine / 2) + blot;

            if (bx == 0 || by == 0 || bx == 1) {

                delta -= 26;

            } else if (bx == 2 || by == 1) {

                delta += 16;

            } else if (bx == half - 1 || by == half - 1) {

                delta -= 14;

            }

            tex -> pixels[(y * size) + x] = scale_rgb(base_col, delta);

        }

    }

    tex_build_maps(tex, 3.8f, 0.16f);

    return 1;

}

int tex_make_metal(Texture *tex, int size, u32 base_col) {

    int     y;
    int     x;
    int     panel;
    int     riv;
    int     riv_far;

    if (!tex_alloc_base(tex, size, size)) { return 0; }

    panel   = (size >= 8) ? (size / 2) : 4;
    riv     = (panel >= 16) ? (panel / 8) : 2;
    riv_far = panel - 1 - riv;

    for (y = 0; y < size; ++y) {

        int     py = y % panel;

        for (x = 0; x < size; ++x) {

            int     px    = x % panel;
            int     brush = (((x * 5) ^ ((y >> 1) * 11)) & 7) - 3;
            int     delta = brush;
            int     dxr;
            int     dyr;

            if (px == 0 || py == 0) {

                delta = -42;

            } else if (px == 1 || py == 1) {

                delta = 28;

            } else if (px == panel - 1 || py == panel - 1) {

                delta = -22;

            } else {

                dxr = (px < (panel / 2)) ? (px - riv) : (px - riv_far);
                dyr = (py < (panel / 2)) ? (py - riv) : (py - riv_far);

                if ((dxr * dxr) + (dyr * dyr) <= 2) { delta = 42; }

            }

            tex -> pixels[(y * size) + x] = scale_rgb(base_col, delta);

        }

    }

    tex_build_maps(tex, 3.4f, 0.50f);

    return 1;

}

int tex_make_wood(Texture *tex, int size, u32 base_col) {

    int     y;
    int     x;
    int     plank_w;

    if (!tex_alloc_base(tex, size, size)) { return 0; }

    plank_w = (size >= 16) ? (size / 4) : 4;

    for (y = 0; y < size; ++y) {

        for (x = 0; x < size; ++x) {

            int     pid   = x / plank_w;
            int     plank = x % plank_w;
            int     wave  = (int)(3.0f * (float)sin((double)((float)y * 0.18f + (float)pid * 1.3f)));
            int     grain = (((x + wave) * 19 ^ (y * 5)) & 15) - 7;
            int     delta = grain;

            if (plank == 0 ||
                (y <= 1 && (pid & 1) == 0) ||
                ((y == (size / 2) || y == (size / 2) + 1) && (pid & 1) == 1)) {

                delta = -34;

            } else if (plank == 1) {

                delta += 12;

            }

            tex -> pixels[(y * size) + x] = scale_rgb(base_col, delta);

        }

    }

    tex_build_maps(tex, 3.0f, 0.14f);

    return 1;

}

int tex_make_tech(Texture *tex, int size, u32 base_col, u32 accent_col) {

    int     y;
    int     x;
    int     cell;

    if (!tex_alloc_base(tex, size, size)) { return 0; }

    cell = (size >= 8) ? (size / 2) : 4;

    for (y = 0; y < size; ++y) {

        int     py = y % cell;

        for (x = 0; x < size; ++x) {

            int     px = x % cell;
            u32     col;

            if (py >= (cell * 7 / 16) && py <= (cell * 9 / 16) &&
                px >= (cell / 8) && px <= (cell * 7 / 8)) {

                col = accent_col;

            } else if (px == 0 || py == 0 || px == cell - 1 || py == cell - 1) {

                col = scale_rgb(base_col, -34);

            } else if ((px == 2 || px == cell - 3) &&
                       (py >= (cell / 8) && py <= (cell * 7 / 8))) {

                col = scale_rgb(base_col, 24);

            } else {

                int     n = (((x * 13) ^ ((y >> 1) * 9)) & 7) - 3;

                col = scale_rgb(base_col, n);

            }

            tex -> pixels[(y * size) + x] = col;

        }

    }

    tex_build_maps(tex, 3.4f, 0.52f);

    return 1;

}

int tex_make_water(Texture *tex, int size, u32 base_col) {

    int     y;
    int     x;

    if (!tex_alloc_base(tex, size, size)) { return 0; }

    for (y = 0; y < size; ++y) {

        for (x = 0; x < size; ++x) {

            float   fx = ((float)x / (float)size) * 6.2831853f;
            float   fy = ((float)y / (float)size) * 6.2831853f;
            float   w  = (float)sin((double)(fx * 2.0f + fy)) +
                         (float)cos((double)(fy * 3.0f - fx));
            int     d  = (int)(w * 18.0f);

            tex -> pixels[(y * size) + x] = scale_rgb(base_col, d);

        }

    }

    tex_build_maps(tex, 3.6f, 0.65f);

    return 1;

}

int tex_load_bmp24_mem(Texture *tex, const u8 *data, u32 size) {

    u32     offset;
    int     w;
    s32     raw_h;
    int     h;
    int     top_down;
    u16     bpp;
    u32     row_bytes;
    int     y;
    int     x;

    if (!tex || !data || size < 54) { return 0; }

    if (data[0] != 'B' || data[1] != 'M') { return 0; }

    offset = read_u32_le(data + 10);
    w      = (int)read_s32_le(data + 18);
    raw_h  = read_s32_le(data + 22);
    bpp    = read_u16_le(data + 28);

    if (raw_h < 0) {

        h        = (int)(-raw_h);
        top_down = 1;

    } else {

        h        = (int)raw_h;
        top_down = 0;

    }

    if (w <= 0 || h <= 0 || w > 2048 || h > 2048 || bpp != 24) { return 0; }

    row_bytes = (u32)(((w * 3) + 3) & ~3);

    if (offset > size || (size - offset) < (row_bytes * (u32)h)) { return 0; }

    if (!tex_alloc_base(tex, w, h)) { return 0; }

    for (y = 0; y < h; ++y) {

        int         dst_y = top_down ? y : (h - 1 - y);
        const u8   *row   = data + offset + ((u32)y * row_bytes);

        for (x = 0; x < w; ++x) {

            u8      b = row[(x * 3) + 0];
            u8      g = row[(x * 3) + 1];
            u8      r = row[(x * 3) + 2];

            tex -> pixels[(dst_y * w) + x] = PACK_RGB(r, g, b);

        }

    }

    tex_build_maps(tex, 2.4f, 0.18f);

    return 1;

}

int tex_load_bmp24(Texture *tex, const char *path) {

    FILE   *fp;
    long    fsize;
    u8     *buf;
    int     ok;

    if (!tex || !path) { return 0; }

    fp = fopen(path, "rb");

    if (!fp) { return 0; }

    fseek(fp, 0, SEEK_END);
    fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (fsize < 54 || fsize > 16777216L) {

        fclose(fp);

        return 0;

    }

    buf = (u8 *)malloc((size_t)fsize);

    if (!buf) {

        fclose(fp);

        return 0;

    }

    if (fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize) {

        free(buf);
        fclose(fp);

        return 0;

    }

    fclose(fp);

    ok = tex_load_bmp24_mem(tex, buf, (u32)fsize);
    free(buf);

    return ok;

}

void tex_free(Texture *tex) {

    if (!tex) { return; }

    if (tex -> pixels) {

        free(tex -> pixels);
        tex -> pixels = NULL;

    }

    if (tex -> normals) {

        free(tex -> normals);
        tex -> normals = NULL;

    }

    if (tex -> spec_map) {

        free(tex -> spec_map);
        tex -> spec_map = NULL;

    }

}

static int fast_floor_i(float x) {

    int     i = (int)x;

    return (x < (float)i) ? (i - 1) : i;

}

u32 tex_sample_nearest(const Texture *tex, float u, float v) {

    int     tx;
    int     ty;

    if (!tex || !tex -> pixels) { return 0u; }

    tx = wrap_coord(fast_floor_i(u * (float)tex -> width),
                    tex -> width,
                    tex -> pot_w);
    ty = wrap_coord(fast_floor_i(v * (float)tex -> height),
                    tex -> height,
                    tex -> pot_h);

    return tex -> pixels[(ty * tex -> width) + tx];

}

u32 tex_sample_bilinear(const Texture *tex, float u, float v) {

    float   fx;
    float   fy;
    int     x0;
    int     y0;
    int     x1;
    int     y1;
    int     wx;
    int     wy;
    int     iw_x;
    int     iw_y;
    u32     c00;
    u32     c10;
    u32     c01;
    u32     c11;
    u32     r;
    u32     g;
    u32     b;

    if (!tex || !tex -> pixels) { return 0u; }

    fx   = (u * (float)tex -> width) - 0.5f;
    fy   = (v * (float)tex -> height) - 0.5f;
    x0   = fast_floor_i(fx);
    y0   = fast_floor_i(fy);
    wx   = (int)((fx - (float)x0) * 256.0f);
    wy   = (int)((fy - (float)y0) * 256.0f);

    if (wx < 0)   { wx = 0; }
    if (wx > 256) { wx = 256; }
    if (wy < 0)   { wy = 0; }
    if (wy > 256) { wy = 256; }

    iw_x = 256 - wx;
    iw_y = 256 - wy;

    x1   = wrap_coord(x0 + 1, tex -> width,  tex -> pot_w);
    y1   = wrap_coord(y0 + 1, tex -> height, tex -> pot_h);
    x0   = wrap_coord(x0,     tex -> width,  tex -> pot_w);
    y0   = wrap_coord(y0,     tex -> height, tex -> pot_h);

    c00  = tex -> pixels[(y0 * tex -> width) + x0];
    c10  = tex -> pixels[(y0 * tex -> width) + x1];
    c01  = tex -> pixels[(y1 * tex -> width) + x0];
    c11  = tex -> pixels[(y1 * tex -> width) + x1];

    r = ((((c00 >> 16) & 0xFFu) * (u32)(iw_x * iw_y)) +
         (((c10 >> 16) & 0xFFu) * (u32)(wx   * iw_y)) +
         (((c01 >> 16) & 0xFFu) * (u32)(iw_x * wy))   +
         (((c11 >> 16) & 0xFFu) * (u32)(wx   * wy))) >> 16;

    g = ((((c00 >>  8) & 0xFFu) * (u32)(iw_x * iw_y)) +
         (((c10 >>  8) & 0xFFu) * (u32)(wx   * iw_y)) +
         (((c01 >>  8) & 0xFFu) * (u32)(iw_x * wy))   +
         (((c11 >>  8) & 0xFFu) * (u32)(wx   * wy))) >> 16;

    b = ((( c00        & 0xFFu) * (u32)(iw_x * iw_y)) +
         (( c10        & 0xFFu) * (u32)(wx   * iw_y)) +
         (( c01        & 0xFFu) * (u32)(iw_x * wy))   +
         (( c11        & 0xFFu) * (u32)(wx   * wy))) >> 16;

    return PACK_RGB(r, g, b);

}
