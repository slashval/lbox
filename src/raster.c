#include    "raster.h"
#include    "draw.h"
#include    <math.h>
#include    <stdlib.h>
#include    <string.h>

typedef struct {

    Vec4    clip;
    Vec3    world;
    float   u;
    float   v;
    float   lu;
    float   lv;
    float   ao;

} ClipVert;

typedef struct {

    float   x;
    float   y;
    float   inv_z;
    float   u_oz;
    float   v_oz;
    float   lu_oz;
    float   lv_oz;
    float   wx_oz;
    float   wy_oz;
    float   wz_oz;
    float   ao_oz;

} ScanVert;

static float    g_r_sin_lut[256];
static int      g_r_sin_ready = 0;

static float fast_sin_r(float rad) {

    int     idx;

    if (!g_r_sin_ready) {

        int     i;

        for (i = 0; i < 256; ++i) {

            g_r_sin_lut[i] = (float)sin((double)(((float)i / 256.0f) * 6.2831853f));

        }

        g_r_sin_ready = 1;

    }

    idx = (int)(rad * (256.0f / 6.2831853f)) & 255;

    return g_r_sin_lut[idx];

}

static float fast_cos_r(float rad) {

    return fast_sin_r(rad + 1.5707963f);

}

static float fast_inv_sqrt_r(float x) {

    float   xhalf;
    u32     i;

    if (x <= 0.000001f) { return 0.0f; }

    xhalf = 0.5f * x;
    memcpy(&i, &x, sizeof(i));
    i = 0x5f3759dfu - (i >> 1);
    memcpy(&x, &i, sizeof(x));
    x = x * (1.5f - (xhalf * x * x));

    return x;

}

static int ceil_float_int(float v) {

    int     i = (int)v;

    return ((float)i < v) ? (i + 1) : i;

}

static int fast_floor_r(float v) {

    int     i = (int)v;

    return (v < (float)i) ? (i - 1) : i;

}

static int clamp_255_r(int v) {

    if (v < 0)   { return 0; }
    if (v > 255) { return 255; }

    return v;

}

static u32 shade_color(u32 c, float lit) {

    int     r;
    int     g;
    int     b;

    if (lit < 0.15f) { lit = 0.15f; }
    if (lit > 1.0f)  { lit = 1.0f;  }

    r = (int)((float)((c >> 16) & 0xFFu) * lit);
    g = (int)((float)((c >>  8) & 0xFFu) * lit);
    b = (int)((float)( c        & 0xFFu) * lit);

    return PACK_RGB(r, g, b);

}

static u32 apply_fog_only(u32 px,
                          float depth,
                          u32 fog_col,
                          float fog_start,
                          float inv_fog_range) {

    float   fog;
    int     fi;
    int     inv_fi;
    int     r;
    int     g;
    int     b;
    int     fr;
    int     fg;
    int     fb;

    fog = (depth - fog_start) * inv_fog_range;

    if (fog <= 0.0f) { return px; }
    if (fog >  1.0f) { fog = 1.0f; }

    fi     = (int)(fog * 256.0f);
    inv_fi = 256 - fi;

    r      = (int)((px      >> 16) & 0xFFu);
    g      = (int)((px      >>  8) & 0xFFu);
    b      = (int)( px             & 0xFFu);
    fr     = (int)((fog_col >> 16) & 0xFFu);
    fg     = (int)((fog_col >>  8) & 0xFFu);
    fb     = (int)( fog_col        & 0xFFu);

    r      = ((r * inv_fi) + (fr * fi)) >> 8;
    g      = ((g * inv_fi) + (fg * fi)) >> 8;
    b      = ((b * inv_fi) + (fb * fi)) >> 8;

    return PACK_RGB(r, g, b);

}

static float edge_fn(float ax,
                     float ay,
                     float bx,
                     float by,
                     float cx,
                     float cy) {

    return ((bx - ax) * (cy - ay)) - ((by - ay) * (cx - ax));

}

static float face_light(Vec3 p0, Vec3 p1, Vec3 p2) {

    Vec3    n;
    Vec3    light;
    float   lit;

    n     = v3_norm(v3_cross(v3_sub(p1, p0), v3_sub(p2, p0)));
    light = v3_norm(v3_make(0.35f, 0.85f, 0.45f));
    lit   = v3_dot(n, light);

    if (lit < 0.0f) { lit = -lit * 0.45f; }

    return lit;

}

static float plane_eval(Vec4 c, int plane) {

    switch (plane) {

        case 0:  return c.z;
        case 1:  return c.w - c.z;
        case 2:  return c.w + c.x;
        case 3:  return c.w - c.x;
        case 4:  return c.w + c.y;
        case 5:  return c.w - c.y;
        default: return 0.0f;

    }

}

static ClipVert lerp_clip_vert(ClipVert a, ClipVert b, float t) {

    ClipVert    nv;

    nv.clip.x  = a.clip.x  + ((b.clip.x  - a.clip.x)  * t);
    nv.clip.y  = a.clip.y  + ((b.clip.y  - a.clip.y)  * t);
    nv.clip.z  = a.clip.z  + ((b.clip.z  - a.clip.z)  * t);
    nv.clip.w  = a.clip.w  + ((b.clip.w  - a.clip.w)  * t);
    nv.world.x = a.world.x + ((b.world.x - a.world.x) * t);
    nv.world.y = a.world.y + ((b.world.y - a.world.y) * t);
    nv.world.z = a.world.z + ((b.world.z - a.world.z) * t);
    nv.u       = a.u       + ((b.u       - a.u)       * t);
    nv.v       = a.v       + ((b.v       - a.v)       * t);
    nv.lu      = a.lu      + ((b.lu      - a.lu)      * t);
    nv.lv      = a.lv      + ((b.lv      - a.lv)      * t);
    nv.ao      = a.ao      + ((b.ao      - a.ao)      * t);

    return nv;

}

static int clip_poly_plane(const ClipVert *in,
                           int in_count,
                           ClipVert *out,
                           int max_out,
                           int plane) {

    int     out_count;
    int     i;

    if (in_count <= 0) { return 0; }

    out_count = 0;

    for (i = 0; i < in_count; ++i) {

        ClipVert    a;
        ClipVert    b;
        float       da;
        float       db;
        int         a_in;
        int         b_in;

        a    = in[i];
        b    = in[(i + 1) % in_count];
        da   = plane_eval(a.clip, plane);
        db   = plane_eval(b.clip, plane);
        a_in = (da >= 0.0f);
        b_in = (db >= 0.0f);

        if (a_in && b_in) {

            if (out_count < max_out) { out[out_count++] = b; }

        } else if (a_in && !b_in) {

            float   denom = da - db;
            float   t     = (denom != 0.0f) ? (da / denom) : 0.0f;

            if (t < 0.0f) { t = 0.0f; }
            if (t > 1.0f) { t = 1.0f; }

            if (out_count < max_out) { out[out_count++] = lerp_clip_vert(a, b, t); }

        } else if (!a_in && b_in) {

            float   denom = da - db;
            float   t     = (denom != 0.0f) ? (da / denom) : 0.0f;

            if (t < 0.0f) { t = 0.0f; }
            if (t > 1.0f) { t = 1.0f; }

            if (out_count < max_out) { out[out_count++] = lerp_clip_vert(a, b, t); }
            if (out_count < max_out) { out[out_count++] = b; }

        }

    }

    return out_count;

}

static int clip_tri_frustum(const ClipVert in[3], ClipVert out[12]) {

    ClipVert    buf[12];
    int         count;
    int         plane;

    buf[0] = in[0];
    buf[1] = in[1];
    buf[2] = in[2];
    count  = 3;

    for (plane = 0; plane < 6; ++plane) {

        if ((plane & 1) == 0) {

            count = clip_poly_plane(buf, count, out, 12, plane);

        } else {

            count = clip_poly_plane(out, count, buf, 12, plane);

        }

        if (count < 3) { return 0; }

    }

    for (plane = 0; plane < count; ++plane) { out[plane] = buf[plane]; }

    return count;

}

static ScanVert project_clip_vert(ClipVert cv, int w, int h) {

    ScanVert    s;
    float       inv_w;

    inv_w   = (cv.clip.w > 0.0001f) ? (1.0f / cv.clip.w) : 0.0f;

    s.x     = ((cv.clip.x * inv_w) + 1.0f) * 0.5f * (float)w;
    s.y     = (1.0f - (cv.clip.y * inv_w)) * 0.5f * (float)h;
    s.inv_z = inv_w;
    s.u_oz  = cv.u       * inv_w;
    s.v_oz  = cv.v       * inv_w;
    s.lu_oz = cv.lu      * inv_w;
    s.lv_oz = cv.lv      * inv_w;
    s.wx_oz = cv.world.x * inv_w;
    s.wy_oz = cv.world.y * inv_w;
    s.wz_oz = cv.world.z * inv_w;
    s.ao_oz = cv.ao      * inv_w;

    return s;

}

static ScanVert lerp_scan_vert(ScanVert a, ScanVert b, float t) {

    ScanVert    r;

    r.x     = a.x     + ((b.x     - a.x)     * t);
    r.y     = a.y     + ((b.y     - a.y)     * t);
    r.inv_z = a.inv_z + ((b.inv_z - a.inv_z) * t);
    r.u_oz  = a.u_oz  + ((b.u_oz  - a.u_oz)  * t);
    r.v_oz  = a.v_oz  + ((b.v_oz  - a.v_oz)  * t);
    r.lu_oz = a.lu_oz + ((b.lu_oz - a.lu_oz) * t);
    r.lv_oz = a.lv_oz + ((b.lv_oz - a.lv_oz) * t);
    r.wx_oz = a.wx_oz + ((b.wx_oz - a.wx_oz) * t);
    r.wy_oz = a.wy_oz + ((b.wy_oz - a.wy_oz) * t);
    r.wz_oz = a.wz_oz + ((b.wz_oz - a.wz_oz) * t);
    r.ao_oz = a.ao_oz + ((b.ao_oz - a.ao_oz) * t);

    return r;

}

static void sort_scan_verts_y(ScanVert *s0, ScanVert *s1, ScanVert *s2) {

    ScanVert    tmp;

    if (s0 -> y > s1 -> y) { tmp = *s0; *s0 = *s1; *s1 = tmp; }
    if (s1 -> y > s2 -> y) { tmp = *s1; *s1 = *s2; *s2 = tmp; }
    if (s0 -> y > s1 -> y) { tmp = *s0; *s0 = *s1; *s1 = tmp; }

}

static void draw_wire_overlay(Framebuffer *fb,
                              ScanVert s0,
                              ScanVert s1,
                              ScanVert s2,
                              u32 color) {

    fb_line(fb, (int)s0.x, (int)s0.y, (int)s1.x, (int)s1.y, color);
    fb_line(fb, (int)s1.x, (int)s1.y, (int)s2.x, (int)s2.y, color);
    fb_line(fb, (int)s2.x, (int)s2.y, (int)s0.x, (int)s0.y, color);

}

static int wrap_tex_i(int v, int dim, int is_pot) {

    if (is_pot) { return v & (dim - 1); }

    v %= dim;
    if (v < 0) { v += dim; }

    return v;

}

static u32 fast_tex_bilinear_r(const Texture *tex, float u, float v) {

    float   fx;
    float   fy;
    int     x0;
    int     y0;
    int     x1;
    int     y1;
    int     wx;
    int     wy;
    int     iwx;
    int     iwy;
    u32     c00;
    u32     c10;
    u32     c01;
    u32     c11;
    u32     r;
    u32     g;
    u32     b;
    int     w;
    int     h;

    w   = tex -> width;
    h   = tex -> height;
    fx  = (u * (float)w) - 0.5f;
    fy  = (v * (float)h) - 0.5f;
    x0  = fast_floor_r(fx);
    y0  = fast_floor_r(fy);
    wx  = (int)((fx - (float)x0) * 256.0f);
    wy  = (int)((fy - (float)y0) * 256.0f);

    if (wx < 0)   { wx = 0; }
    if (wx > 256) { wx = 256; }
    if (wy < 0)   { wy = 0; }
    if (wy > 256) { wy = 256; }

    iwx = 256 - wx;
    iwy = 256 - wy;

    if (tex -> pot_w) {

        int     m = w - 1;

        x1 = (x0 + 1) & m;
        x0 = x0 & m;

    } else {

        x1 = wrap_tex_i(x0 + 1, w, 0);
        x0 = wrap_tex_i(x0,     w, 0);

    }

    if (tex -> pot_h) {

        int     m = h - 1;

        y1 = (y0 + 1) & m;
        y0 = y0 & m;

    } else {

        y1 = wrap_tex_i(y0 + 1, h, 0);
        y0 = wrap_tex_i(y0,     h, 0);

    }

    c00 = tex -> pixels[(y0 * w) + x0];
    c10 = tex -> pixels[(y0 * w) + x1];
    c01 = tex -> pixels[(y1 * w) + x0];
    c11 = tex -> pixels[(y1 * w) + x1];

    r = ((((c00 >> 16) & 0xFFu) * (u32)(iwx * iwy)) +
         (((c10 >> 16) & 0xFFu) * (u32)(wx  * iwy)) +
         (((c01 >> 16) & 0xFFu) * (u32)(iwx * wy))  +
         (((c11 >> 16) & 0xFFu) * (u32)(wx  * wy))) >> 16;

    g = ((((c00 >>  8) & 0xFFu) * (u32)(iwx * iwy)) +
         (((c10 >>  8) & 0xFFu) * (u32)(wx  * iwy)) +
         (((c01 >>  8) & 0xFFu) * (u32)(iwx * wy))  +
         (((c11 >>  8) & 0xFFu) * (u32)(wx  * wy))) >> 16;

    b = ((( c00        & 0xFFu) * (u32)(iwx * iwy)) +
         (( c10        & 0xFFu) * (u32)(wx  * iwy)) +
         (( c01        & 0xFFu) * (u32)(iwx * wy))  +
         (( c11        & 0xFFu) * (u32)(wx  * wy))) >> 16;

    return PACK_RGB(r, g, b);

}

int zb_init(ZBuffer *zb, int w, int h) {

    if (!zb || w <= 0 || h <= 0) { return 0; }

    zb -> width  = w;
    zb -> height = h;
    zb -> inv_z  = (float *)malloc((size_t)(w * h) * sizeof(float));

    if (!zb -> inv_z) { return 0; }

    zb_clear(zb);

    return 1;

}

void zb_free(ZBuffer *zb) {

    if (zb && zb -> inv_z) {

        free(zb -> inv_z);
        zb -> inv_z = NULL;

    }

}

void zb_clear(ZBuffer *zb) {

    int     i;
    int     count;

    if (!zb || !zb -> inv_z) { return; }

    count = zb -> width * zb -> height;

    for (i = 0; i < count; ++i) { zb -> inv_z[i] = 0.0f; }

}

void zb_visualize(Framebuffer *fb, const ZBuffer *zb) {

    int     i;
    int     count;

    if (!fb || !fb -> pixels || !zb || !zb -> inv_z) { return; }

    count = fb -> width * fb -> height;

    for (i = 0; i < count; ++i) {

        float   iz;
        int     val;

        iz  = zb -> inv_z[i];
        val = (int)(iz * 200.0f);

        if (val < 0)   { val = 0; }
        if (val > 255) { val = 255; }

        fb -> pixels[i] = PACK_RGB(val, val, val);

    }

}

int lm_init(Lightmap *lm, int w, int h) {

    int     i;
    int     count;

    if (!lm || w <= 0 || h <= 0) { return 0; }

    lm -> width  = w;
    lm -> height = h;
    lm -> rgb    = (u32 *)malloc((size_t)(w * h) * sizeof(u32));

    if (!lm -> rgb) { return 0; }

    count = w * h;

    for (i = 0; i < count; ++i) { lm -> rgb[i] = PACK_RGB(160, 160, 160); }

    return 1;

}

void lm_free(Lightmap *lm) {

    if (lm && lm -> rgb) {

        free(lm -> rgb);
        lm -> rgb = NULL;

    }

}

u32 lm_sample_bilinear(const Lightmap *lm, float lu, float lv) {

    float   fx;
    float   fy;
    int     x0;
    int     y0;
    int     x1;
    int     y1;
    int     wx;
    int     wy;
    int     iwx;
    int     iwy;
    u32     c00;
    u32     c10;
    u32     c01;
    u32     c11;
    u32     r;
    u32     g;
    u32     b;

    if (!lm || !lm -> rgb) { return PACK_RGB(180, 180, 180); }

    if (lu < 0.0f) { lu = 0.0f; }
    if (lu > 1.0f) { lu = 1.0f; }
    if (lv < 0.0f) { lv = 0.0f; }
    if (lv > 1.0f) { lv = 1.0f; }

    fx  = lu * (float)(lm -> width  - 1);
    fy  = lv * (float)(lm -> height - 1);
    x0  = (int)fx;
    y0  = (int)fy;
    x1  = (x0 + 1 < lm -> width)  ? (x0 + 1) : (lm -> width  - 1);
    y1  = (y0 + 1 < lm -> height) ? (y0 + 1) : (lm -> height - 1);
    wx  = (int)((fx - (float)x0) * 256.0f);
    wy  = (int)((fy - (float)y0) * 256.0f);
    iwx = 256 - wx;
    iwy = 256 - wy;

    c00 = lm -> rgb[(y0 * lm -> width) + x0];
    c10 = lm -> rgb[(y0 * lm -> width) + x1];
    c01 = lm -> rgb[(y1 * lm -> width) + x0];
    c11 = lm -> rgb[(y1 * lm -> width) + x1];

    r = ((((c00 >> 16) & 0xFFu) * (u32)(iwx * iwy)) +
         (((c10 >> 16) & 0xFFu) * (u32)(wx  * iwy)) +
         (((c01 >> 16) & 0xFFu) * (u32)(iwx * wy))  +
         (((c11 >> 16) & 0xFFu) * (u32)(wx  * wy))) >> 16;

    g = ((((c00 >>  8) & 0xFFu) * (u32)(iwx * iwy)) +
         (((c10 >>  8) & 0xFFu) * (u32)(wx  * iwy)) +
         (((c01 >>  8) & 0xFFu) * (u32)(iwx * wy))  +
         (((c11 >>  8) & 0xFFu) * (u32)(wx  * wy))) >> 16;

    b = ((( c00        & 0xFFu) * (u32)(iwx * iwy)) +
         (( c10        & 0xFFu) * (u32)(wx  * iwy)) +
         (( c01        & 0xFFu) * (u32)(iwx * wy))  +
         (( c11        & 0xFFu) * (u32)(wx  * wy))) >> 16;

    return PACK_RGB(r, g, b);

}

void rast_stats_reset(RastStats *stats) {

    if (!stats) { return; }

    memset(stats, 0, sizeof(*stats));

}

static void draw_scan_flat(Framebuffer *fb,
                           ZBuffer *zb,
                           PostBuffer *pb,
                           ScanVert s0,
                           ScanVert s1,
                           ScanVert s2,
                           u32 col,
                           int emissive,
                           RastStats *stats) {

    int     y0;
    int     y1;
    int     y;
    float   h_total;

    sort_scan_verts_y(&s0, &s1, &s2);
    h_total = s2.y - s0.y;

    if (h_total < 0.0001f) { return; }

    y0 = ceil_float_int(s0.y - 0.5f);
    y1 = ceil_float_int(s2.y - 0.5f) - 1;

    if (y0 < 0)             { y0 = 0; }
    if (y1 >= fb -> height) { y1 = fb -> height - 1; }

    for (y = y0; y <= y1; ++y) {

        float   py = (float)y + 0.5f;
        float   ta = (py - s0.y) / h_total;
        float   tb;
        float   xl;
        float   xr;
        float   izl;
        float   izr;
        float   dx;
        float   diz;
        float   iz;
        int     xs;
        int     xe;
        int     x;
        int     row;

        xl  = s0.x     + ((s2.x     - s0.x)     * ta);
        izl = s0.inv_z + ((s2.inv_z - s0.inv_z) * ta);

        if (py < s1.y) {

            float   hs = s1.y - s0.y;

            tb  = (hs > 0.0001f) ? ((py - s0.y) / hs) : 0.0f;
            xr  = s0.x     + ((s1.x     - s0.x)     * tb);
            izr = s0.inv_z + ((s1.inv_z - s0.inv_z) * tb);

        } else {

            float   hs = s2.y - s1.y;

            tb  = (hs > 0.0001f) ? ((py - s1.y) / hs) : 0.0f;
            xr  = s1.x     + ((s2.x     - s1.x)     * tb);
            izr = s1.inv_z + ((s2.inv_z - s1.inv_z) * tb);

        }

        if (xl > xr) {

            float   tx = xl;
            float   tz = izl;

            xl  = xr;  izl = izr;
            xr  = tx;  izr = tz;

        }

        xs = ceil_float_int(xl - 0.5f);
        xe = ceil_float_int(xr - 0.5f) - 1;

        if (xs < 0)            { xs = 0; }
        if (xe >= fb -> width) { xe = fb -> width - 1; }

        if (xe < xs) { continue; }

        dx  = xr - xl;
        diz = (dx > 0.0001f) ? ((izr - izl) / dx) : 0.0f;
        iz  = izl + (diz * (((float)xs + 0.5f) - xl));
        row = y * fb -> width;

        for (x = xs; x <= xe; ++x) {

            int     idx = row + x;

            if (iz > zb -> inv_z[idx]) {

                zb -> inv_z[idx]  = iz;
                fb -> pixels[idx] = col;

                if (emissive && pb && pb -> glow_mask) { pb -> glow_mask[idx] = 255; }

                if (stats) { ++stats -> pixels_drawn; }

            }

            iz += diz;

        }

    }

}

void rast_tri_flat(Framebuffer *fb,
                   ZBuffer *zb,
                   PostBuffer *pb,
                   Mat4 model,
                   Mat4 view,
                   Mat4 proj,
                   Vec3 v0,
                   Vec3 v1,
                   Vec3 v2,
                   u32 base_color,
                   int emissive,
                   const RastConfig *cfg,
                   RastStats *stats) {

    Mat4        mvp;
    Vec3        wp[3];
    ClipVert    in[3];
    ClipVert    clipped[12];
    float       lit;
    u32         col;
    int         nverts;
    int         i;
    int         wire;

    if (!fb || !zb || !fb -> pixels || !zb -> inv_z) { return; }

    if (stats) { ++stats -> tris_submitted; }

    wire  = (cfg && cfg -> wireframe);

    wp[0] = m4_mul_point(model, v0);
    wp[1] = m4_mul_point(model, v1);
    wp[2] = m4_mul_point(model, v2);

    lit   = face_light(wp[0], wp[1], wp[2]);
    col   = emissive ? base_color : shade_color(base_color, 0.32f + (lit * 0.68f));
    mvp   = m4_mul(proj, m4_mul(view, model));

    for (i = 0; i < 3; ++i) {

        Vec3    src = (i == 0) ? v0 : (i == 1) ? v1 : v2;
        Vec4    pt;

        pt.x        = src.x;
        pt.y        = src.y;
        pt.z        = src.z;
        pt.w        = 1.0f;
        in[i].clip  = m4_mul_v4(mvp, pt);
        in[i].world = wp[i];
        in[i].u     = 0.0f;
        in[i].v     = 0.0f;
        in[i].lu    = 0.0f;
        in[i].lv    = 0.0f;
        in[i].ao    = 1.0f;

    }

    nverts = clip_tri_frustum(in, clipped);

    if (nverts < 3) {

        if (stats) { ++stats -> tris_clipped; }

        return;

    }

    for (i = 1; i + 1 < nverts; ++i) {

        ScanVert    s0;
        ScanVert    s1;
        ScanVert    s2;
        float       area;

        s0   = project_clip_vert(clipped[0],     fb -> width, fb -> height);
        s1   = project_clip_vert(clipped[i],     fb -> width, fb -> height);
        s2   = project_clip_vert(clipped[i + 1], fb -> width, fb -> height);
        area = edge_fn(s0.x, s0.y, s1.x, s1.y, s2.x, s2.y);

        if (area <= 0.0f) {

            if (stats) { ++stats -> tris_culled; }

            continue;

        }

        if (stats) { ++stats -> tris_drawn; }

        draw_scan_flat(fb, zb, pb, s0, s1, s2, col, emissive, stats);

        if (wire) { draw_wire_overlay(fb, s0, s1, s2, PACK_RGB(60, 255, 160)); }

    }

}

void rast_tri_tex(Framebuffer *fb,
                  ZBuffer *zb,
                  const Texture *tex,
                  Mat4 model,
                  Mat4 view,
                  Mat4 proj,
                  Vertex v0,
                  Vertex v1,
                  Vertex v2,
                  u32 fog_col,
                  const RastConfig *cfg,
                  RastStats *stats) {

    Material    mat;
    ShadedVert  sv0;
    ShadedVert  sv1;
    ShadedVert  sv2;
    Vec3        n;

    mat     = shader_default_material(SHADER_STANDARD);
    n       = v3_norm(v3_cross(v3_sub(v1.pos, v0.pos), v3_sub(v2.pos, v0.pos)));

    sv0.pos = v0.pos; sv0.u = v0.u; sv0.v = v0.v; sv0.lu = 0.5f; sv0.lv = 0.5f; sv0.ao = 1.0f;
    sv1.pos = v1.pos; sv1.u = v1.u; sv1.v = v1.v; sv1.lu = 0.5f; sv1.lv = 0.5f; sv1.ao = 1.0f;
    sv2.pos = v2.pos; sv2.u = v2.u; sv2.v = v2.v; sv2.lu = 0.5f; sv2.lv = 0.5f; sv2.ao = 1.0f;

    rast_tri_shaded(fb,
                    zb,
                    NULL,
                    tex,
                    NULL,
                    &mat,
                    n,
                    v3_make(1.0f, 0.0f, 0.0f),
                    v3_make(0.0f, 1.0f, 0.0f),
                    NULL,
                    0,
                    model,
                    view,
                    proj,
                    sv0,
                    sv1,
                    sv2,
                    fog_col,
                    cfg,
                    stats);

}

static void eval_span_dyn_knot(Vec3 wp,
                                 Vec3 surf_n,
                                 Vec3 cam_pos,
                                 const Material *mat,
                                 const DynLight *lights,
                                 int light_count,
                                 int want_spec,
                                 int want_dom,
                                 float *out_r,
                                 float *out_g,
                                 float *out_b,
                                 float *out_sr,
                                 float *out_sg,
                                 float *out_sb,
                                 Vec3 *out_dom_dir,
                                 float *out_dom_w) {

    float   lr      = 0.0f;
    float   lg      = 0.0f;
    float   lb      = 0.0f;
    float   sr      = 0.0f;
    float   sg      = 0.0f;
    float   sb      = 0.0f;
    float   acc_dx  = 0.0f;
    float   acc_dy  = 0.0f;
    float   acc_dz  = 0.0f;
    float   total_w = 0.0f;
    float   vdx     = 0.0f;
    float   vdy     = 0.0f;
    float   vdz     = 0.0f;
    int     i;

    if (want_spec || mat -> type == SHADER_WATER) {

        float   vx   = cam_pos.x - wp.x;
        float   vy   = cam_pos.y - wp.y;
        float   vz   = cam_pos.z - wp.z;
        float   vinv = fast_inv_sqrt_r((vx * vx) + (vy * vy) + (vz * vz));

        vdx = vx * vinv;
        vdy = vy * vinv;
        vdz = vz * vinv;

        if (mat -> type == SHADER_WATER) {

            float   ndv     = (surf_n.x * vdx) + (surf_n.y * vdy) + (surf_n.z * vdz);
            float   fresnel = 1.0f - ndv;

            if (fresnel < 0.0f) { fresnel = 0.0f; }
            if (fresnel > 1.0f) { fresnel = 1.0f; }

            fresnel = fresnel * fresnel;
            lr     += fresnel * 0.25f;
            lg     += fresnel * 0.35f;
            lb     += fresnel * 0.45f;

        }

    }

    for (i = 0; i < light_count; ++i) {

        const DynLight *dl = &lights[i];
        float           tx = dl -> pos.x - wp.x;
        float           ty = dl -> pos.y - wp.y;
        float           tz = dl -> pos.z - wp.z;
        float           d2 = (tx * tx) + (ty * ty) + (tz * tz);
        float           r2 = dl -> radius * dl -> radius;
        float           inv_d;
        float           dist;
        float           att;
        float           lx;
        float           ly;
        float           lz;
        float           ndotl;

        if (d2 >= r2 || d2 < 0.00001f) { continue; }

        inv_d = fast_inv_sqrt_r(d2);
        dist  = d2 * inv_d;
        lx    = tx * inv_d;
        ly    = ty * inv_d;
        lz    = tz * inv_d;
        att   = 1.0f - (dist / dl -> radius);
        att   = att * att * dl -> intensity;

        if (dl -> is_spot) {

            float   spot = -((lx * dl -> dir.x) + (ly * dl -> dir.y) + (lz * dl -> dir.z));

            if (spot < dl -> cos_cone) { continue; }

            {

                float   cone = (spot - dl -> cos_cone) / (1.0f - dl -> cos_cone);

                if (cone > 1.0f) { cone = 1.0f; }
                att *= cone;

            }

        }

        ndotl = (surf_n.x * lx) + (surf_n.y * ly) + (surf_n.z * lz);

        if (ndotl > 0.0f) {

            float   c = ndotl * att;

            lr += dl -> r * c;
            lg += dl -> g * c;
            lb += dl -> b * c;

            if (want_dom) {

                acc_dx  += lx * c;
                acc_dy  += ly * c;
                acc_dz  += lz * c;
                total_w += c;

            }

            if (want_spec) {

                float   hx   = lx + vdx;
                float   hy   = ly + vdy;
                float   hz   = lz + vdz;
                float   hinv = fast_inv_sqrt_r((hx * hx) + (hy * hy) + (hz * hz));
                float   ndh  = ((surf_n.x * hx) + (surf_n.y * hy) + (surf_n.z * hz)) * hinv;
                float   vis  = ndotl * 4.0f;

                if (vis > 1.0f) { vis = 1.0f; }

                if (ndh > 0.0f) {

                    float   x2 = ndh * ndh;
                    float   x4 = x2 * x2;
                    float   x8 = x4 * x4;
                    float   sp = (mat -> spec_power >= 32.0f) ? (x8 * x8) : (x8 * x4);
                    float   sw = sp * vis * att * mat -> spec_strength;

                    sr += dl -> r * sw;
                    sg += dl -> g * sw;
                    sb += dl -> b * sw;

                }

            }

        }

    }

    *out_r = lr;
    *out_g = lg;
    *out_b = lb;

    if (out_sr) { *out_sr = (sr > 2.0f) ? 2.0f : sr; }
    if (out_sg) { *out_sg = (sg > 2.0f) ? 2.0f : sg; }
    if (out_sb) { *out_sb = (sb > 2.0f) ? 2.0f : sb; }

    if (want_dom && out_dom_dir && out_dom_w) {

        if (total_w > 0.001f) {

            float   dinv = fast_inv_sqrt_r((acc_dx * acc_dx) + (acc_dy * acc_dy) + (acc_dz * acc_dz) + 1e-8f);

            *out_dom_dir = v3_make(acc_dx * dinv, acc_dy * dinv, acc_dz * dinv);
            *out_dom_w   = total_w;

        } else {

            *out_dom_dir = surf_n;
            *out_dom_w   = 0.0f;

        }

    }

}

static void draw_scan_shaded(Framebuffer *fb,
                             ZBuffer *zb,
                             PostBuffer *pb,
                             const Texture *tex,
                             const Lightmap *lm,
                             const Material *mat,
                             Vec3 surf_n,
                             Vec3 surf_t,
                             Vec3 surf_b,
                             const DynLight *lights,
                             int light_count,
                             ScanVert s0,
                             ScanVert s1,
                             ScanVert s2,
                             u32 fog_col,
                             float fog_start,
                             float inv_fog_range,
                             float fallback_lit,
                             const RastConfig *cfg,
                             RastStats *stats) {

    int     y0;
    int     y1;
    int     y;
    float   h_total;
    u32     render_flags;
    int     dbg_mode;
    float   time_sec;
    Vec3    cam_pos;
    int     use_bilinear;
    int     use_custom;
    int     use_lit_shader;
    int     use_lm;
    int     do_norm;
    int     do_spec;
    int     has_tint;
    float   tint_r;
    float   tint_g;
    float   tint_b;
    int     tw;
    int     th;
    int     pot_w;
    int     pot_h;
    float   em_pulse;

    sort_scan_verts_y(&s0, &s1, &s2);
    h_total = s2.y - s0.y;

    if (h_total < 0.0001f) { return; }

    render_flags   = cfg ? cfg -> render_flags : RENDER_FLAGS_LEGACY;
    dbg_mode       = cfg ? cfg -> debug_mode : RAST_DBG_NONE;
    time_sec       = cfg ? cfg -> time_sec : 0.0f;
    cam_pos        = cfg ? cfg -> cam_pos : v3_make(0.0f, 0.0f, 0.0f);
    use_bilinear   = (render_flags & RENDER_FLAG_BILINEAR) != 0u;
    use_lm         = (lm != NULL) && ((render_flags & RENDER_FLAG_LIGHTMAP) != 0u);
    do_norm        = ((render_flags & RENDER_FLAG_NORMALMAP) != 0u) && (tex -> normals != NULL);
    do_spec        = ((render_flags & RENDER_FLAG_SPECULAR)  != 0u) && (mat -> spec_strength > 0.01f);
    use_custom     = (mat -> type >= SHADER_CUSTOM_0);
    use_lit_shader = (light_count > 0) || (mat -> type == SHADER_WATER);
    has_tint       = (mat -> tint != PACK_RGB(255, 255, 255));
    tint_r         = has_tint ? ((float)((mat -> tint >> 16) & 0xFFu) * (1.0f / 255.0f)) : 1.0f;
    tint_g         = has_tint ? ((float)((mat -> tint >>  8) & 0xFFu) * (1.0f / 255.0f)) : 1.0f;
    tint_b         = has_tint ? ((float)( mat -> tint        & 0xFFu) * (1.0f / 255.0f)) : 1.0f;
    tw             = tex -> width;
    th             = tex -> height;
    pot_w          = tex -> pot_w;
    pot_h          = tex -> pot_h;
    em_pulse       = 0.88f + (0.12f * fast_sin_r(time_sec * 3.5f));

    y0 = ceil_float_int(s0.y - 0.5f);
    y1 = ceil_float_int(s2.y - 0.5f) - 1;

    if (y0 < 0)             { y0 = 0; }
    if (y1 >= fb -> height) { y1 = fb -> height - 1; }

    for (y = y0; y <= y1; ++y) {

        float       py = (float)y + 0.5f;
        float       ta = (py - s0.y) / h_total;
        float       tb;
        ScanVert    left;
        ScanVert    right;
        float       dx;
        float       inv_dx;
        float       pre;
        int         xs;
        int         xe;
        int         row;
        float       diz;
        float       du_oz;
        float       dv_oz;
        float       dlu_oz;
        float       dlv_oz;
        float       dwx_oz;
        float       dwy_oz;
        float       dwz_oz;
        float       dao_oz;
        float       iz;
        float       u_oz;
        float       v_oz;
        float       lu_oz;
        float       lv_oz;
        float       wx_oz;
        float       wy_oz;
        float       wz_oz;
        float       ao_oz;
        int         x;

        left = lerp_scan_vert(s0, s2, ta);

        if (py < s1.y) {

            float   hs = s1.y - s0.y;

            tb    = (hs > 0.0001f) ? ((py - s0.y) / hs) : 0.0f;
            right = lerp_scan_vert(s0, s1, tb);

        } else {

            float   hs = s2.y - s1.y;

            tb    = (hs > 0.0001f) ? ((py - s1.y) / hs) : 0.0f;
            right = lerp_scan_vert(s1, s2, tb);

        }

        if (left.x > right.x) {

            ScanVert    tmp = left;

            left  = right;
            right = tmp;

        }

        xs = ceil_float_int(left.x - 0.5f);
        xe = ceil_float_int(right.x - 0.5f) - 1;

        if (xs < 0)            { xs = 0; }
        if (xe >= fb -> width) { xe = fb -> width - 1; }

        if (xe < xs) { continue; }

        dx     = right.x - left.x;
        inv_dx = (dx > 0.0001f) ? (1.0f / dx) : 0.0f;
        pre    = ((float)xs + 0.5f) - left.x;

        diz    = (right.inv_z - left.inv_z) * inv_dx;
        du_oz  = (right.u_oz  - left.u_oz)  * inv_dx;
        dv_oz  = (right.v_oz  - left.v_oz)  * inv_dx;
        dlu_oz = (right.lu_oz - left.lu_oz) * inv_dx;
        dlv_oz = (right.lv_oz - left.lv_oz) * inv_dx;
        dwx_oz = (right.wx_oz - left.wx_oz) * inv_dx;
        dwy_oz = (right.wy_oz - left.wy_oz) * inv_dx;
        dwz_oz = (right.wz_oz - left.wz_oz) * inv_dx;
        dao_oz = (right.ao_oz - left.ao_oz) * inv_dx;

        iz     = left.inv_z + (diz    * pre);
        u_oz   = left.u_oz  + (du_oz  * pre);
        v_oz   = left.v_oz  + (dv_oz  * pre);
        lu_oz  = left.lu_oz + (dlu_oz * pre);
        lv_oz  = left.lv_oz + (dlv_oz * pre);
        wx_oz  = left.wx_oz + (dwx_oz * pre);
        wy_oz  = left.wy_oz + (dwy_oz * pre);
        wz_oz  = left.wz_oz + (dwz_oz * pre);
        ao_oz  = left.ao_oz + (dao_oz * pre);

        row    = y * fb -> width;
        x      = xs;

        {

            int     have_prev_knot = 0;
            float   prev_r         = 0.0f;
            float   prev_g         = 0.0f;
            float   prev_b         = 0.0f;
            float   prev_sr        = 0.0f;
            float   prev_sg        = 0.0f;
            float   prev_sb        = 0.0f;
            Vec3    prev_dom_dir   = surf_n;
            float   prev_dom_w     = 0.0f;
            float   prev_z         = 0.0f;

            while (x <= xe) {

                int     span_len;
                int     span_end;
                float   z0;
                float   z1;
                float   u0;
                float   v0;
                float   lu0;
                float   lv0;
                float   wx0;
                float   wy0;
                float   wz0;
                float   ao0;
                float   du;
                float   dv;
                float   dlu;
                float   dlv;
                float   dwx;
                float   dwy;
                float   dwz;
                float   dao;
                float   dz;
                float   lmr0;
                float   lmg0;
                float   lmb0;
                float   lmr1;
                float   lmg1;
                float   lmb1;
                float   dlmr;
                float   dlmg;
                float   dlmb;
                float   sr0    = 0.0f;
                float   sg0    = 0.0f;
                float   sb0    = 0.0f;
                float   sr1    = 0.0f;
                float   sg1    = 0.0f;
                float   sb1    = 0.0f;
                float   dsr    = 0.0f;
                float   dsg    = 0.0f;
                float   dsb    = 0.0f;
                Vec3    dom_dir0 = surf_n;
                float   dom_w0   = 0.0f;
                Vec3    dom_dir1 = surf_n;
                float   dom_w1   = 0.0f;
                float   ts_lx  = 0.30f;
                float   ts_ly  = 0.50f;
                float   ts_lz  = 0.82f;
                int     fast_span;
                int     k;

                span_end = x + 15;

                if (span_end > xe) { span_end = xe; }

                span_len = span_end - x + 1;
                z0       = have_prev_knot ? prev_z : ((iz > 0.00001f) ? (1.0f / iz) : 100.0f);
                z1       = z0;

                u0       = u_oz  * z0;
                v0       = v_oz  * z0;
                lu0      = lu_oz * z0;
                lv0      = lv_oz * z0;
                wx0      = wx_oz * z0;
                wy0      = wy_oz * z0;
                wz0      = wz_oz * z0;
                ao0      = ao_oz * z0;

                if (have_prev_knot) {

                    lmr0     = prev_r;
                    lmg0     = prev_g;
                    lmb0     = prev_b;
                    sr0      = prev_sr;
                    sg0      = prev_sg;
                    sb0      = prev_sb;
                    dom_dir0 = prev_dom_dir;
                    dom_w0   = prev_dom_w;

                } else {

                    if (use_lm) {

                        u32     c_a = lm_sample_bilinear(lm, lu0, lv0);

                        lmr0 = (float)((c_a >> 16) & 0xFFu) * (1.0f / 255.0f) * ao0;
                        lmg0 = (float)((c_a >>  8) & 0xFFu) * (1.0f / 255.0f) * ao0;
                        lmb0 = (float)( c_a        & 0xFFu) * (1.0f / 255.0f) * ao0;

                    } else {

                        lmr0 = fallback_lit * ao0;
                        lmg0 = fallback_lit * ao0;
                        lmb0 = fallback_lit * ao0;

                    }

                    if (use_lit_shader) {

                        float   dlr0;
                        float   dlg0;
                        float   dlb0;

                        eval_span_dyn_knot(v3_make(wx0, wy0, wz0),
                                           surf_n,
                                           cam_pos,
                                           mat,
                                           lights,
                                           light_count,
                                           do_spec,
                                           do_norm,
                                           &dlr0,
                                           &dlg0,
                                           &dlb0,
                                           &sr0,
                                           &sg0,
                                           &sb0,
                                           &dom_dir0,
                                           &dom_w0);

                        lmr0 += dlr0 + mat -> emissive;
                        lmg0 += dlg0 + mat -> emissive;
                        lmb0 += dlb0 + mat -> emissive;

                    } else if (mat -> emissive > 0.0f) {

                        lmr0 += mat -> emissive;
                        lmg0 += mat -> emissive;
                        lmb0 += mat -> emissive;

                    }

                }

                lmr1     = lmr0;
                lmg1     = lmg0;
                lmb1     = lmb0;
                sr1      = sr0;
                sg1      = sg0;
                sb1      = sb0;
                dom_dir1 = dom_dir0;
                dom_w1   = dom_w0;

                if (span_len > 1) {

                    float   step     = (float)span_len;
                    float   inv_span = 1.0f / step;
                    float   iz_end   = iz + (diz * step);
                    float   lu1;
                    float   lv1;
                    float   wx1;
                    float   wy1;
                    float   wz1;
                    float   ao1;

                    z1  = (iz_end > 0.00001f) ? (1.0f / iz_end) : 100.0f;
                    du  = ((u_oz  + (du_oz  * step)) * z1 - u0)  * inv_span;
                    dv  = ((v_oz  + (dv_oz  * step)) * z1 - v0)  * inv_span;
                    lu1 = (lu_oz + (dlu_oz * step)) * z1;
                    lv1 = (lv_oz + (dlv_oz * step)) * z1;
                    dlu = (lu1 - lu0) * inv_span;
                    dlv = (lv1 - lv0) * inv_span;
                    wx1 = (wx_oz + (dwx_oz * step)) * z1;
                    wy1 = (wy_oz + (dwy_oz * step)) * z1;
                    wz1 = (wz_oz + (dwz_oz * step)) * z1;
                    ao1 = (ao_oz + (dao_oz * step)) * z1;
                    dwx = (wx1 - wx0) * inv_span;
                    dwy = (wy1 - wy0) * inv_span;
                    dwz = (wz1 - wz0) * inv_span;
                    dao = (ao1 - ao0) * inv_span;
                    dz  = (z1 - z0) * inv_span;

                    if (use_lm) {

                        u32     c_b = lm_sample_bilinear(lm, lu1, lv1);

                        lmr1 = (float)((c_b >> 16) & 0xFFu) * (1.0f / 255.0f) * ao1;
                        lmg1 = (float)((c_b >>  8) & 0xFFu) * (1.0f / 255.0f) * ao1;
                        lmb1 = (float)( c_b        & 0xFFu) * (1.0f / 255.0f) * ao1;

                    } else {

                        lmr1 = fallback_lit * ao1;
                        lmg1 = fallback_lit * ao1;
                        lmb1 = fallback_lit * ao1;

                    }

                    if (use_lit_shader) {

                        float   dlr1;
                        float   dlg1;
                        float   dlb1;

                        eval_span_dyn_knot(v3_make(wx1, wy1, wz1),
                                           surf_n,
                                           cam_pos,
                                           mat,
                                           lights,
                                           light_count,
                                           do_spec,
                                           do_norm,
                                           &dlr1,
                                           &dlg1,
                                           &dlb1,
                                           &sr1,
                                           &sg1,
                                           &sb1,
                                           &dom_dir1,
                                           &dom_w1);

                        lmr1 += dlr1 + mat -> emissive;
                        lmg1 += dlg1 + mat -> emissive;
                        lmb1 += dlb1 + mat -> emissive;

                    } else if (mat -> emissive > 0.0f) {

                        lmr1 += mat -> emissive;
                        lmg1 += mat -> emissive;
                        lmb1 += mat -> emissive;

                    }

                    dlmr           = (lmr1 - lmr0) * inv_span;
                    dlmg           = (lmg1 - lmg0) * inv_span;
                    dlmb           = (lmb1 - lmb0) * inv_span;
                    dsr            = (sr1  - sr0)  * inv_span;
                    dsg            = (sg1  - sg0)  * inv_span;
                    dsb            = (sb1  - sb0)  * inv_span;
                    prev_r         = lmr1;
                    prev_g         = lmg1;
                    prev_b         = lmb1;
                    prev_sr        = sr1;
                    prev_sg        = sg1;
                    prev_sb        = sb1;
                    prev_dom_dir   = dom_dir1;
                    prev_dom_w     = dom_w1;
                    prev_z         = z1;
                    have_prev_knot = 1;

                } else {

                    du = dv = dlu = dlv = dwx = dwy = dwz = dao = dz = 0.0f;
                    dlmr = dlmg = dlmb = 0.0f;
                    dsr  = dsg  = dsb  = 0.0f;
                    have_prev_knot     = 0;

                }

                if (do_norm && (dom_w0 + dom_w1) > 0.01f) {

                    float   md_x = (dom_dir0.x * dom_w0) + (dom_dir1.x * dom_w1);
                    float   md_y = (dom_dir0.y * dom_w0) + (dom_dir1.y * dom_w1);
                    float   md_z = (dom_dir0.z * dom_w0) + (dom_dir1.z * dom_w1);
                    float   md_i = fast_inv_sqrt_r((md_x * md_x) + (md_y * md_y) + (md_z * md_z) + 1e-8f);
                    Vec3    dom  = v3_make(md_x * md_i, md_y * md_i, md_z * md_i);
                    float   lz   = v3_dot(dom, surf_n);
                    float   inv_lz;

                    if (lz < 0.30f) { lz = 0.30f; }

                    inv_lz = 1.0f / lz;
                    ts_lx  = v3_dot(dom, surf_t) * inv_lz * 0.55f;
                    ts_ly  = v3_dot(dom, surf_b) * inv_lz * 0.55f;
                    ts_lz  = 1.0f;

                }

                if (stats && use_lit_shader && light_count > 0) {

                    stats -> light_evals += (u32)light_count;

                }

                fast_span = (!use_custom &&
                             !use_bilinear &&
                             mat -> type != SHADER_WATER &&
                             mat -> type != SHADER_EMISSIVE &&
                             dbg_mode == RAST_DBG_NONE &&
                             pot_w &&
                             pot_h);

                if (fast_span) {

                    float   scale_u = mat -> uv_scale_u * (float)tw * 65536.0f;
                    float   scale_v = mat -> uv_scale_v * (float)th * 65536.0f;
                    s32     u_fp    = (s32)(u0 * scale_u);
                    s32     v_fp    = (s32)(v0 * scale_v);
                    s32     du_fp   = (s32)(du * scale_u);
                    s32     dv_fp   = (s32)(dv * scale_v);
                    s32     lr_fp   = (s32)(lmr0 * tint_r * 65536.0f);
                    s32     lg_fp   = (s32)(lmg0 * tint_g * 65536.0f);
                    s32     lb_fp   = (s32)(lmb0 * tint_b * 65536.0f);
                    s32     dlr_fp  = (s32)(dlmr * tint_r * 65536.0f);
                    s32     dlg_fp  = (s32)(dlmg * tint_g * 65536.0f);
                    s32     dlb_fp  = (s32)(dlmb * tint_b * 65536.0f);
                    s32     sr_fp   = (s32)(sr0 * 255.0f * 65536.0f);
                    s32     sg_fp   = (s32)(sg0 * 255.0f * 65536.0f);
                    s32     sb_fp   = (s32)(sb0 * 255.0f * 65536.0f);
                    s32     dsr_fp  = (s32)(dsr * 255.0f * 65536.0f);
                    s32     dsg_fp  = (s32)(dsg * 255.0f * 65536.0f);
                    s32     dsb_fp  = (s32)(dsb * 255.0f * 65536.0f);
                    float   f0      = (z0 - fog_start) * inv_fog_range;
                    float   f1      = (z1 - fog_start) * inv_fog_range;
                    s32     fog_fp;
                    s32     dfog_fp;
                    int     fr_i    = (int)((fog_col >> 16) & 0xFFu);
                    int     fg_i    = (int)((fog_col >>  8) & 0xFFu);
                    int     fb_i    = (int)( fog_col        & 0xFFu);
                    int     mask_w  = tw - 1;
                    int     mask_h  = th - 1;
                    const u32 *tex_px = tex -> pixels;
                    const s8  *n_ptr  = do_norm ? tex -> normals : NULL;
                    const u8  *sp_ptr = tex -> spec_map;
                    u32    *fb_ptr  = fb -> pixels + row + x;
                    float  *zb_ptr  = zb -> inv_z + row + x;
                    u8     *gm_ptr  = (pb && pb -> glow_mask && mat -> emissive > 0.35f)
                                      ? (pb -> glow_mask + row + x)
                                      : NULL;
                    int     klx     = (int)(ts_lx * 256.0f);
                    int     kly     = (int)(ts_ly * 256.0f);
                    int     klz     = (int)(ts_lz * 256.0f);
                    u32     drawn   = 0u;

                    if (f0 < 0.0f) { f0 = 0.0f; }
                    if (f0 > 1.0f) { f0 = 1.0f; }
                    if (f1 < 0.0f) { f1 = 0.0f; }
                    if (f1 > 1.0f) { f1 = 1.0f; }

                    fog_fp  = (s32)(f0 * 65536.0f);
                    dfog_fp = (span_len > 1)
                              ? (s32)(((f1 - f0) / (float)span_len) * 65536.0f)
                              : 0;

                    for (k = 0; k < span_len; ++k) {

                        if (iz > zb_ptr[k]) {

                            int     tx     = (int)(u_fp >> 16) & mask_w;
                            int     ty     = (int)(v_fp >> 16) & mask_h;
                            int     tidx   = (ty * tw) + tx;
                            u32     alb    = tex_px[tidx];
                            int     ar     = (int)((alb >> 16) & 0xFFu);
                            int     ag     = (int)((alb >>  8) & 0xFFu);
                            int     ab     = (int)( alb        & 0xFFu);
                            int     lr_q   = (int)(lr_fp >> 8);
                            int     lg_q   = (int)(lg_fp >> 8);
                            int     lb_q   = (int)(lb_fp >> 8);
                            int     bump_s = 256;
                            int     sr_q   = 0;
                            int     sg_q   = 0;
                            int     sb_q   = 0;
                            int     or_c;
                            int     og_c;
                            int     ob_c;
                            int     fi;

                            if (n_ptr) {

                                int     nx   = n_ptr[(tidx * 3) + 0];
                                int     ny   = n_ptr[(tidx * 3) + 1];
                                int     nz   = n_ptr[(tidx * 3) + 2];
                                int     bump = ((nx * klx) + (ny * kly) + (nz * klz)) >> 7;

                                if (bump < 148) { bump = 148; }
                                if (bump > 352) { bump = 352; }

                                lr_q   = (lr_q * bump) >> 8;
                                lg_q   = (lg_q * bump) >> 8;
                                lb_q   = (lb_q * bump) >> 8;
                                bump_s = (bump + 256) >> 1;

                            }

                            if (do_spec) {

                                int     sm   = sp_ptr ? (int)sp_ptr[tidx] : 64;
                                int     sp_q = (sm * bump_s) >> 8;

                                if (sr_fp > 0) { sr_q = ((int)(sr_fp >> 16) * sp_q) >> 8; }
                                if (sg_fp > 0) { sg_q = ((int)(sg_fp >> 16) * sp_q) >> 8; }
                                if (sb_fp > 0) { sb_q = ((int)(sb_fp >> 16) * sp_q) >> 8; }

                            }

                            or_c = clamp_255_r(((ar * lr_q) >> 8) + sr_q);
                            og_c = clamp_255_r(((ag * lg_q) >> 8) + sg_q);
                            ob_c = clamp_255_r(((ab * lb_q) >> 8) + sb_q);

                            fi = (int)(fog_fp >> 8);

                            if (fi > 0) {

                                int     inv_f;

                                if (fi > 256) { fi = 256; }

                                inv_f = 256 - fi;
                                or_c  = ((or_c * inv_f) + (fr_i * fi)) >> 8;
                                og_c  = ((og_c * inv_f) + (fg_i * fi)) >> 8;
                                ob_c  = ((ob_c * inv_f) + (fb_i * fi)) >> 8;

                            }

                            zb_ptr[k] = iz;
                            fb_ptr[k] = PACK_RGB(or_c, og_c, ob_c);

                            if (gm_ptr) { gm_ptr[k] = 255; }

                            ++drawn;

                        }

                        iz     += diz;
                        u_fp   += du_fp;
                        v_fp   += dv_fp;
                        lr_fp  += dlr_fp;
                        lg_fp  += dlg_fp;
                        lb_fp  += dlb_fp;
                        sr_fp  += dsr_fp;
                        sg_fp  += dsg_fp;
                        sb_fp  += dsb_fp;
                        fog_fp += dfog_fp;

                    }

                    if (stats) { stats -> pixels_drawn += drawn; }

                } else {

                    for (k = 0; k < span_len; ++k) {

                        int     px_x = x + k;
                        int     idx  = row + px_x;

                        if (iz > zb -> inv_z[idx]) {

                            float   su = u0 * mat -> uv_scale_u;
                            float   sv = v0 * mat -> uv_scale_v;
                            u32     final_col;

                            if (mat -> type == SHADER_WATER) {

                                su += fast_sin_r((sv * 9.0f) + (time_sec * 2.6f)) * 0.035f;
                                sv += fast_cos_r((su * 9.0f) - (time_sec * 2.1f)) * 0.035f;

                            }

                            if (dbg_mode == RAST_DBG_NORMALS) {

                                int     nr = clamp_255_r((int)((surf_n.x * 0.5f + 0.5f) * 255.0f));
                                int     ng = clamp_255_r((int)((surf_n.y * 0.5f + 0.5f) * 255.0f));
                                int     nb = clamp_255_r((int)((surf_n.z * 0.5f + 0.5f) * 255.0f));

                                final_col = PACK_RGB(nr, ng, nb);

                            } else if (dbg_mode == RAST_DBG_LIGHTMAP) {

                                final_col = lm ? lm_sample_bilinear(lm, lu0, lv0)
                                               : PACK_RGB(160, 160, 160);

                            } else {

                                int     tx   = fast_floor_r(su * (float)tw);
                                int     ty   = fast_floor_r(sv * (float)th);
                                int     tidx;
                                u32     albedo;

                                tx     = wrap_tex_i(tx, tw, pot_w);
                                ty     = wrap_tex_i(ty, th, pot_h);
                                tidx   = (ty * tw) + tx;
                                albedo = use_bilinear
                                         ? fast_tex_bilinear_r(tex, su, sv)
                                         : tex -> pixels[tidx];

                                if (use_custom) {

                                    ShaderFragIn    fin;
                                    u32             lit_px;

                                    fin.world_pos    = v3_make(wx0, wy0, wz0);
                                    fin.normal       = surf_n;
                                    fin.tangent      = surf_t;
                                    fin.bitangent    = surf_b;
                                    fin.cam_pos      = cam_pos;
                                    fin.u            = su;
                                    fin.v            = sv;
                                    fin.depth        = z0;
                                    fin.time_sec     = time_sec;
                                    fin.albedo       = albedo;
                                    fin.lightmap_rgb = lm ? lm_sample_bilinear(lm, lu0, lv0)
                                                          : PACK_RGB(170, 170, 170);
                                    fin.ao           = ao0;
                                    fin.spec_mask    = tex -> spec_map ? tex -> spec_map[tidx] : 64;
                                    fin.ts_nx        = tex -> normals ? tex -> normals[(tidx * 3) + 0] : 0;
                                    fin.ts_ny        = tex -> normals ? tex -> normals[(tidx * 3) + 1] : 0;
                                    fin.ts_nz        = tex -> normals ? tex -> normals[(tidx * 3) + 2] : 127;

                                    lit_px    = shader_eval_fragment(&fin, mat, lights, light_count, render_flags);
                                    final_col = apply_fog_only(lit_px, z0, fog_col, fog_start, inv_fog_range);

                                } else if (mat -> type == SHADER_EMISSIVE) {

                                    int     rr = clamp_255_r((int)((float)((albedo >> 16) & 0xFFu) * em_pulse * tint_r));
                                    int     rg = clamp_255_r((int)((float)((albedo >>  8) & 0xFFu) * em_pulse * tint_g));
                                    int     rb = clamp_255_r((int)((float)( albedo        & 0xFFu) * em_pulse * tint_b));

                                    final_col = apply_fog_only(PACK_RGB(rr, rg, rb),
                                                               z0, fog_col, fog_start, inv_fog_range);

                                } else {

                                    float   lr_c   = lmr0;
                                    float   lg_c   = lmg0;
                                    float   lb_c   = lmb0;
                                    float   sr_c   = 0.0f;
                                    float   sg_c   = 0.0f;
                                    float   sb_c   = 0.0f;
                                    float   bump_s = 1.0f;
                                    int     ar_i;
                                    int     ag_i;
                                    int     ab_i;
                                    int     out_r;
                                    int     out_g;
                                    int     out_b;

                                    if (do_norm) {

                                        float   nx   = (float)tex -> normals[(tidx * 3) + 0] * (1.0f / 127.0f);
                                        float   ny   = (float)tex -> normals[(tidx * 3) + 1] * (1.0f / 127.0f);
                                        float   nz   = (float)tex -> normals[(tidx * 3) + 2] * (1.0f / 127.0f);
                                        float   bump = (nx * ts_lx) + (ny * ts_ly) + (nz * ts_lz);

                                        if (bump < 0.58f) { bump = 0.58f; }
                                        if (bump > 1.38f) { bump = 1.38f; }

                                        lr_c  *= bump;
                                        lg_c  *= bump;
                                        lb_c  *= bump;
                                        bump_s = 0.5f * (bump + 1.0f);

                                    }

                                    if (do_spec) {

                                        float   sm = tex -> spec_map
                                                     ? ((float)tex -> spec_map[tidx] * (1.0f / 255.0f))
                                                     : 0.25f;
                                        float   sw = sm * bump_s * 255.0f;

                                        if (sr0 > 0.0f) { sr_c = sr0 * sw; }
                                        if (sg0 > 0.0f) { sg_c = sg0 * sw; }
                                        if (sb0 > 0.0f) { sb_c = sb0 * sw; }

                                    }

                                    ar_i  = (int)((float)((albedo >> 16) & 0xFFu) * tint_r);
                                    ag_i  = (int)((float)((albedo >>  8) & 0xFFu) * tint_g);
                                    ab_i  = (int)((float)( albedo        & 0xFFu) * tint_b);
                                    out_r = clamp_255_r((int)(((float)ar_i * lr_c) + sr_c));
                                    out_g = clamp_255_r((int)(((float)ag_i * lg_c) + sg_c));
                                    out_b = clamp_255_r((int)(((float)ab_i * lb_c) + sb_c));

                                    final_col = apply_fog_only(PACK_RGB(out_r, out_g, out_b),
                                                               z0, fog_col, fog_start, inv_fog_range);

                                }

                            }

                            zb -> inv_z[idx]  = iz;
                            fb -> pixels[idx] = final_col;

                            if (pb && pb -> glow_mask && mat -> emissive > 0.35f) {

                                pb -> glow_mask[idx] = 255;

                            }

                            if (stats) { ++stats -> pixels_drawn; }

                        }

                        iz   += diz;
                        u0   += du;
                        v0   += dv;
                        lu0  += dlu;
                        lv0  += dlv;
                        wx0  += dwx;
                        wy0  += dwy;
                        wz0  += dwz;
                        ao0  += dao;
                        z0   += dz;
                        lmr0 += dlmr;
                        lmg0 += dlmg;
                        lmb0 += dlmb;
                        sr0  += dsr;
                        sg0  += dsg;
                        sb0  += dsb;

                    }

                }

                u_oz  += du_oz  * (float)span_len;
                v_oz  += dv_oz  * (float)span_len;
                lu_oz += dlu_oz * (float)span_len;
                lv_oz += dlv_oz * (float)span_len;
                wx_oz += dwx_oz * (float)span_len;
                wy_oz += dwy_oz * (float)span_len;
                wz_oz += dwz_oz * (float)span_len;
                ao_oz += dao_oz * (float)span_len;
                x     += span_len;

            }

        }

    }

}

void rast_tri_shaded(Framebuffer *fb,
                     ZBuffer *zb,
                     PostBuffer *pb,
                     const Texture *tex,
                     const Lightmap *lm,
                     const Material *mat,
                     Vec3 surf_n,
                     Vec3 surf_t,
                     Vec3 surf_b,
                     const DynLight *lights,
                     int light_count,
                     Mat4 model,
                     Mat4 view,
                     Mat4 proj,
                     ShadedVert v0,
                     ShadedVert v1,
                     ShadedVert v2,
                     u32 fog_col,
                     const RastConfig *cfg,
                     RastStats *stats) {

    Mat4        mvp;
    Vec3        wp[3];
    ClipVert    in[3];
    ClipVert    clipped[12];
    Material    def_mat;
    float       fog_start;
    float       fog_range;
    float       inv_fog_range;
    float       fallback_lit;
    int         nverts;
    int         i;
    int         wire;

    if (!fb || !zb || !fb -> pixels || !zb -> inv_z) { return; }
    if (!tex || !tex -> pixels)                      { return; }

    if (stats) { ++stats -> tris_submitted; }

    if (!mat) {

        def_mat = shader_default_material(SHADER_STANDARD);
        mat     = &def_mat;

    }

    fog_start = cfg ? cfg -> fog_start : 4.0f;
    fog_range = cfg ? (cfg -> fog_end - cfg -> fog_start) : 18.0f;

    if (fog_range < 0.5f) { fog_range = 0.5f; }

    inv_fog_range = 1.0f / fog_range;
    wire          = (cfg && cfg -> wireframe);
    wp[0]         = m4_mul_point(model, v0.pos);
    wp[1]         = m4_mul_point(model, v1.pos);
    wp[2]         = m4_mul_point(model, v2.pos);
    fallback_lit  = 0.40f + (face_light(wp[0], wp[1], wp[2]) * 0.60f);
    mvp           = m4_mul(proj, m4_mul(view, model));

    for (i = 0; i < 3; ++i) {

        ShadedVert  src = (i == 0) ? v0 : (i == 1) ? v1 : v2;
        Vec4        pt;

        pt.x        = src.pos.x;
        pt.y        = src.pos.y;
        pt.z        = src.pos.z;
        pt.w        = 1.0f;
        in[i].clip  = m4_mul_v4(mvp, pt);
        in[i].world = wp[i];
        in[i].u     = src.u;
        in[i].v     = src.v;
        in[i].lu    = src.lu;
        in[i].lv    = src.lv;
        in[i].ao    = src.ao;

    }

    nverts = clip_tri_frustum(in, clipped);

    if (nverts < 3) {

        if (stats) { ++stats -> tris_clipped; }

        return;

    }

    for (i = 1; i + 1 < nverts; ++i) {

        ScanVert    s0;
        ScanVert    s1;
        ScanVert    s2;
        float       area;

        s0   = project_clip_vert(clipped[0],     fb -> width, fb -> height);
        s1   = project_clip_vert(clipped[i],     fb -> width, fb -> height);
        s2   = project_clip_vert(clipped[i + 1], fb -> width, fb -> height);
        area = edge_fn(s0.x, s0.y, s1.x, s1.y, s2.x, s2.y);

        if (area <= 0.0f) {

            if (stats) { ++stats -> tris_culled; }

            continue;

        }

        if (stats) { ++stats -> tris_drawn; }

        draw_scan_shaded(fb,
                         zb,
                         pb,
                         tex,
                         lm,
                         mat,
                         surf_n,
                         surf_t,
                         surf_b,
                         lights,
                         light_count,
                         s0,
                         s1,
                         s2,
                         fog_col,
                         fog_start,
                         inv_fog_range,
                         fallback_lit,
                         cfg,
                         stats);

        if (wire) { draw_wire_overlay(fb, s0, s1, s2, PACK_RGB(80, 230, 255)); }

    }

}
