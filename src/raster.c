#include    "raster.h"
#include    <stdlib.h>

typedef struct {

    float   x;
    float   y;
    float   inv_z;

} ScreenVert;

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

static float edge_fn(float ax, float ay, float bx, float by, float cx, float cy) {

    return ((cx - ax) * (by - ay)) - ((cy - ay) * (bx - ax));

}

static int clip_near_view(const Vec3 in[3], Vec3 out[4], float znear) {

    int     count;
    int     i;
    Vec3    a;
    Vec3    b;
    int     a_in;
    int     b_in;
    float   t;

    count = 0;

    for (i = 0; i < 3; ++i) {

        a    = in[i];
        b    = in[(i + 1) % 3];
        a_in = (a.z >= znear);
        b_in = (b.z >= znear);

        if (a_in && b_in) {

            out[count++] = b;

        } else if (a_in && !b_in) {

            t            = (znear - a.z) / (b.z - a.z);
            out[count++] = v3_add(a, v3_scale(v3_sub(b, a), t));

        } else if (!a_in && b_in) {

            t            = (znear - a.z) / (b.z - a.z);
            out[count++] = v3_add(a, v3_scale(v3_sub(b, a), t));
            out[count++] = b;

        }

    }

    return count;

}

static ScreenVert project_view(Mat4 proj, Vec3 p, int w, int h) {

    Vec4        v;
    Vec4        c;
    ScreenVert  s;
    float       inv_w;

    v.x     = p.x;
    v.y     = p.y;
    v.z     = p.z;
    v.w     = 1.0f;

    c       = m4_mul_v4(proj, v);
    inv_w   = 1.0f / c.w;

    s.x     = (c.x * inv_w + 1.0f) * 0.5f * (float)w;
    s.y     = (1.0f - c.y * inv_w) * 0.5f * (float)h;
    s.inv_z = inv_w;

    return s;

}

static void draw_screen_tri(Framebuffer *fb,
                            ZBuffer *zb,
                            ScreenVert s0,
                            ScreenVert s1,
                            ScreenVert s2,
                            u32 color) {

    float   area;
    float   inv_area;
    int     min_x;
    int     max_x;
    int     min_y;
    int     max_y;
    int     x;
    int     y;

    area = edge_fn(s0.x, s0.y, s1.x, s1.y, s2.x, s2.y);

    if (area <= 0.0f) { return; }

    inv_area = 1.0f / area;

    min_x = (int)s0.x;
    if ((int)s1.x < min_x) { min_x = (int)s1.x; }
    if ((int)s2.x < min_x) { min_x = (int)s2.x; }

    max_x = (int)s0.x;
    if ((int)s1.x > max_x) { max_x = (int)s1.x; }
    if ((int)s2.x > max_x) { max_x = (int)s2.x; }

    min_y = (int)s0.y;
    if ((int)s1.y < min_y) { min_y = (int)s1.y; }
    if ((int)s2.y < min_y) { min_y = (int)s2.y; }

    max_y = (int)s0.y;
    if ((int)s1.y > max_y) { max_y = (int)s1.y; }
    if ((int)s2.y > max_y) { max_y = (int)s2.y; }

    if (min_x < 0)               { min_x = 0; }
    if (min_y < 0)               { min_y = 0; }
    if (max_x >= fb -> width)    { max_x = fb -> width  - 1; }
    if (max_y >= fb -> height)   { max_y = fb -> height - 1; }

    for (y = min_y; y <= max_y; ++y) {

        float   py  = (float)y + 0.5f;
        int     row = y * fb -> width;

        for (x = min_x; x <= max_x; ++x) {

            float   px = (float)x + 0.5f;
            float   w0 = edge_fn(s1.x, s1.y, s2.x, s2.y, px, py);
            float   w1 = edge_fn(s2.x, s2.y, s0.x, s0.y, px, py);
            float   w2 = edge_fn(s0.x, s0.y, s1.x, s1.y, px, py);

            if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) {

                float   iz;
                int     idx;

                w0  *= inv_area;
                w1  *= inv_area;
                w2  *= inv_area;
                iz   = (w0 * s0.inv_z) + (w1 * s1.inv_z) + (w2 * s2.inv_z);
                idx  = row + x;

                if (iz > zb -> inv_z[idx]) {

                    zb -> inv_z[idx]  = iz;
                    fb -> pixels[idx] = color;

                }

            }

        }

    }

}

int zb_init(ZBuffer *zb, int w, int h) {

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

void rast_tri_flat(Framebuffer *fb,
                   ZBuffer *zb,
                   Mat4 model,
                   Mat4 view,
                   Mat4 proj,
                   Vec3 v0,
                   Vec3 v1,
                   Vec3 v2,
                   u32 base_color) {

    Mat4        mv;
    Vec3        vp[3];
    Vec3        clipped[4];
    Vec3        n;
    Vec3        light;
    float       lit;
    u32         col;
    int         nverts;
    int         i;
    Vec4        t;

    mv = m4_mul(view, model);

    t.x = v0.x; t.y = v0.y; t.z = v0.z; t.w = 1.0f; t = m4_mul_v4(mv, t);
    vp[0] = v3_make(t.x, t.y, t.z);

    t.x = v1.x; t.y = v1.y; t.z = v1.z; t.w = 1.0f; t = m4_mul_v4(mv, t);
    vp[1] = v3_make(t.x, t.y, t.z);

    t.x = v2.x; t.y = v2.y; t.z = v2.z; t.w = 1.0f; t = m4_mul_v4(mv, t);
    vp[2] = v3_make(t.x, t.y, t.z);

    n     = v3_norm(v3_cross(v3_sub(vp[1], vp[0]), v3_sub(vp[2], vp[0])));
    light = v3_norm(v3_make(0.35f, 0.7f, -0.6f));
    lit   = v3_dot(n, light);

    if (lit < 0.0f) { lit = -lit * 0.4f; }

    col    = shade_color(base_color, 0.25f + (lit * 0.75f));
    nverts = clip_near_view(vp, clipped, 0.15f);

    if (nverts < 3) { return; }

    for (i = 1; i + 1 < nverts; ++i) {

        ScreenVert  s0;
        ScreenVert  s1;
        ScreenVert  s2;

        s0 = project_view(proj, clipped[0],     fb -> width, fb -> height);
        s1 = project_view(proj, clipped[i],     fb -> width, fb -> height);
        s2 = project_view(proj, clipped[i + 1], fb -> width, fb -> height);

        draw_screen_tri(fb, zb, s0, s1, s2, col);

    }

}