#include    "shader.h"
#include    <math.h>
#include    <stdlib.h>
#include    <string.h>

typedef struct {

    LboxShaderFn    fn;
    void           *userdata;

} CustomShaderSlot;

static CustomShaderSlot g_custom_shaders[SHADER_MAX_CUSTOM];
static float            g_sin_lut[256];
static int              g_sin_lut_ready = 0;

static int clamp_255(int v) {

    if (v < 0)   { return 0; }
    if (v > 255) { return 255; }

    return v;

}

static float clamp_01(float v) {

    if (v < 0.0f) { return 0.0f; }
    if (v > 1.0f) { return 1.0f; }

    return v;

}

static float fast_sin_rad(float rad) {

    int     idx;

    if (!g_sin_lut_ready) {

        int     i;

        for (i = 0; i < 256; ++i) {

            g_sin_lut[i] = (float)sin((double)(((float)i / 256.0f) * 6.2831853f));

        }

        g_sin_lut_ready = 1;

    }

    idx = (int)(rad * (256.0f / 6.2831853f)) & 255;

    return g_sin_lut[idx];

}

void shader_init_registry(void) {

    memset(g_custom_shaders, 0, sizeof(g_custom_shaders));

}

int shader_register(int slot, LboxShaderFn fn, void *userdata) {

    if (slot < 0 || slot >= SHADER_MAX_CUSTOM) { return 0; }

    g_custom_shaders[slot].fn       = fn;
    g_custom_shaders[slot].userdata = userdata;

    return 1;

}

Material shader_default_material(ShaderType type) {

    Material    m;

    m.type          = type;
    m.spec_strength = 0.0f;
    m.spec_power    = 24.0f;
    m.emissive      = 0.0f;
    m.uv_scale_u    = 1.0f;
    m.uv_scale_v    = 1.0f;
    m.tint          = PACK_RGB(255, 255, 255);

    if (type == SHADER_EMISSIVE) {

        m.emissive      = 1.0f;
        m.spec_strength = 0.0f;

    } else if (type == SHADER_WATER) {

        m.spec_strength = 0.92f;
        m.spec_power    = 56.0f;
        m.emissive      = 0.12f;

    } else if (type == SHADER_HOLOGRAM) {

        m.emissive      = 0.90f;
        m.spec_strength = 0.35f;

    } else if (type == SHADER_METAL_GLOSS) {

        m.spec_strength = 0.90f;
        m.spec_power    = 44.0f;

    }

    return m;

}

static float fast_inv_sqrt(float x) {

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

static Vec3 fast_norm(Vec3 v) {

    float   inv = fast_inv_sqrt((v.x * v.x) + (v.y * v.y) + (v.z * v.z));

    return v3_make(v.x * inv, v.y * inv, v.z * inv);

}

static Vec3 compute_world_normal(const ShaderFragIn *in, u32 render_flags) {

    Vec3    n;

    if ((render_flags & RENDER_FLAG_NORMALMAP) == 0u) { return in -> normal; }

    {

        float   nx = (float)in -> ts_nx * (1.0f / 127.0f);
        float   ny = (float)in -> ts_ny * (1.0f / 127.0f);
        float   nz = (float)in -> ts_nz * (1.0f / 127.0f);

        n.x = (in -> tangent.x * nx) + (in -> bitangent.x * ny) + (in -> normal.x * nz);
        n.y = (in -> tangent.y * nx) + (in -> bitangent.y * ny) + (in -> normal.y * nz);
        n.z = (in -> tangent.z * nx) + (in -> bitangent.z * ny) + (in -> normal.z * nz);

        return n;

    }

}

static float fast_pow_spec(float x, float p) {

    float   x2;
    float   x4;
    float   x8;

    if (x <= 0.0f) { return 0.0f; }

    x2 = x * x;
    x4 = x2 * x2;
    x8 = x4 * x4;

    if (p >= 40.0f) { return x8 * x8 * x8; }
    if (p >= 24.0f) { return x8 * x8; }

    return x8 * x4;

}

u32 shader_eval_fragment(const ShaderFragIn *in,
                         const Material *mat,
                         const DynLight *lights,
                         int light_count,
                         u32 render_flags) {

    float   ar;
    float   ag;
    float   ab;
    float   lr;
    float   lg;
    float   lb;
    float   sr;
    float   sg;
    float   sb;
    Vec3    n;
    Vec3    view_dir;
    int     i;
    float   spec_factor;
    int     do_spec;

    if (mat -> type >= SHADER_CUSTOM_0) {

        int     slot = (int)mat -> type - (int)SHADER_CUSTOM_0;

        if (slot >= 0 && slot < SHADER_MAX_CUSTOM && g_custom_shaders[slot].fn) {

            return g_custom_shaders[slot].fn(in,
                                             mat,
                                             lights,
                                             light_count,
                                             g_custom_shaders[slot].userdata);

        }

    }

    ar = (float)((in -> albedo >> 16) & 0xFFu) / 255.0f;
    ag = (float)((in -> albedo >>  8) & 0xFFu) / 255.0f;
    ab = (float)( in -> albedo        & 0xFFu) / 255.0f;

    if (mat -> tint != PACK_RGB(255, 255, 255)) {

        ar *= (float)((mat -> tint >> 16) & 0xFFu) / 255.0f;
        ag *= (float)((mat -> tint >>  8) & 0xFFu) / 255.0f;
        ab *= (float)( mat -> tint        & 0xFFu) / 255.0f;

    }

    if (mat -> type == SHADER_EMISSIVE) {

        float   pulse = 0.88f + (0.12f * fast_sin_rad(in -> time_sec * 3.5f));
        int     rr    = clamp_255((int)(ar * 255.0f * pulse));
        int     rg    = clamp_255((int)(ag * 255.0f * pulse));
        int     rb    = clamp_255((int)(ab * 255.0f * pulse));

        return PACK_RGB(rr, rg, rb);

    }

    if (mat -> type == SHADER_HOLOGRAM) {

        float   scan = 0.65f + (0.35f * fast_sin_rad((in -> world_pos.y * 18.0f) -
                                                     (in -> time_sec * 8.0f)));
        int     rr   = clamp_255((int)(ar * 255.0f * scan));
        int     rg   = clamp_255((int)(ag * 255.0f * scan));
        int     rb   = clamp_255((int)(ab * 255.0f * scan));

        return PACK_RGB(rr, rg, rb);

    }

    if ((render_flags & RENDER_FLAG_LIGHTMAP) != 0u) {

        lr = ((float)((in -> lightmap_rgb >> 16) & 0xFFu) / 255.0f) * in -> ao;
        lg = ((float)((in -> lightmap_rgb >>  8) & 0xFFu) / 255.0f) * in -> ao;
        lb = ((float)( in -> lightmap_rgb        & 0xFFu) / 255.0f) * in -> ao;

    } else {

        lr = 0.65f * in -> ao;
        lg = 0.65f * in -> ao;
        lb = 0.65f * in -> ao;

    }

    n       = compute_world_normal(in, render_flags);
    sr      = 0.0f;
    sg      = 0.0f;
    sb      = 0.0f;
    do_spec = ((render_flags & RENDER_FLAG_SPECULAR) != 0u) && (mat -> spec_strength > 0.01f);

    if (do_spec || mat -> type == SHADER_WATER) {

        view_dir = fast_norm(v3_sub(in -> cam_pos, in -> world_pos));

    } else {

        view_dir = v3_make(0.0f, 1.0f, 0.0f);

    }

    spec_factor = mat -> spec_strength * ((float)in -> spec_mask * (1.0f / 255.0f));

    if (mat -> type == SHADER_WATER) {

        float   fresnel = 1.0f - clamp_01(v3_dot(n, view_dir));

        fresnel = fresnel * fresnel;
        lr     += fresnel * 0.25f;
        lg     += fresnel * 0.35f;
        lb     += fresnel * 0.45f;

    }

    for (i = 0; i < light_count; ++i) {

        const DynLight *dl = &lights[i];
        Vec3            to_l;
        float           dist_sq;
        float           rad_sq;
        float           inv_dist;
        float           dist;
        float           att;
        float           ndotl;
        Vec3            l_dir;

        if (!dl -> active) { continue; }

        to_l.x  = dl -> pos.x - in -> world_pos.x;
        to_l.y  = dl -> pos.y - in -> world_pos.y;
        to_l.z  = dl -> pos.z - in -> world_pos.z;
        dist_sq = (to_l.x * to_l.x) + (to_l.y * to_l.y) + (to_l.z * to_l.z);
        rad_sq  = dl -> radius * dl -> radius;

        if (dist_sq >= rad_sq || dist_sq < 0.00001f) { continue; }

        inv_dist = fast_inv_sqrt(dist_sq);
        dist     = dist_sq * inv_dist;
        l_dir.x  = to_l.x * inv_dist;
        l_dir.y  = to_l.y * inv_dist;
        l_dir.z  = to_l.z * inv_dist;

        att = 1.0f - (dist / dl -> radius);
        att = att * att * dl -> intensity;

        if (dl -> is_spot) {

            float   spot = -v3_dot(l_dir, dl -> dir);

            if (spot < dl -> cos_cone) { continue; }

            att *= clamp_01((spot - dl -> cos_cone) / (1.0f - dl -> cos_cone));

        }

        ndotl = v3_dot(n, l_dir);

        if (ndotl > 0.0f) {

            float   contrib = ndotl * att;

            lr += dl -> r * contrib;
            lg += dl -> g * contrib;
            lb += dl -> b * contrib;

            if (do_spec) {

                Vec3    h    = fast_norm(v3_add(l_dir, view_dir));
                float   ndh  = v3_dot(n, h);
                float   sp   = fast_pow_spec(ndh, mat -> spec_power) * spec_factor * att;

                sr += dl -> r * sp;
                sg += dl -> g * sp;
                sb += dl -> b * sp;

            }

        }

    }

    if ((render_flags & RENDER_FLAG_NORMALMAP) != 0u) {

        float   bump_shade = 0.85f + (0.25f * ((float)in -> ts_ny / 127.0f));

        lr *= bump_shade;
        lg *= bump_shade;
        lb *= bump_shade;

    }

    {

        float   em = mat -> emissive;
        int     or = clamp_255((int)(((ar * (lr + em)) + sr) * 255.0f));
        int     og = clamp_255((int)(((ag * (lg + em)) + sg) * 255.0f));
        int     ob = clamp_255((int)(((ab * (lb + em)) + sb) * 255.0f));

        return PACK_RGB(or, og, ob);

    }

}

int post_init(PostBuffer *pb, int w, int h) {

    if (!pb || w <= 0 || h <= 0) { return 0; }

    memset(pb, 0, sizeof(*pb));

    pb -> width     = w;
    pb -> height    = h;
    pb -> bw        = w / 4;
    pb -> bh        = h / 4;
    pb -> bloom_a   = (u32 *)malloc((size_t)(pb -> bw * pb -> bh) * sizeof(u32));
    pb -> bloom_b   = (u32 *)malloc((size_t)(pb -> bw * pb -> bh) * sizeof(u32));
    pb -> scratch   = (u32 *)malloc((size_t)(w * h) * sizeof(u32));
    pb -> glow_mask = (u8  *)malloc((size_t)(w * h));

    if (!pb -> bloom_a || !pb -> bloom_b || !pb -> scratch || !pb -> glow_mask) {

        post_free(pb);

        return 0;

    }

    post_clear_glow(pb);

    return 1;

}

void post_free(PostBuffer *pb) {

    if (!pb) { return; }

    if (pb -> bloom_a)   { free(pb -> bloom_a);   pb -> bloom_a   = NULL; }
    if (pb -> bloom_b)   { free(pb -> bloom_b);   pb -> bloom_b   = NULL; }
    if (pb -> scratch)   { free(pb -> scratch);   pb -> scratch   = NULL; }
    if (pb -> glow_mask) { free(pb -> glow_mask); pb -> glow_mask = NULL; }

}

void post_clear_glow(PostBuffer *pb) {

    if (!pb || !pb -> glow_mask) { return; }

    memset(pb -> glow_mask, 0, (size_t)(pb -> width * pb -> height));

}

static void apply_ssao_pass(Framebuffer *fb, const float *inv_z) {

    int     w;
    int     h;
    int     y;
    int     x;
    int     step;

    w    = fb -> width;
    h    = fb -> height;
    step = (h >= 400) ? 2 : 1;

    for (y = step; y < h - step; ++y) {

        int     row  = y * w;
        int     w_st = step * w;

        for (x = step; x < w - step; ++x) {

            int     idx = row + x;
            float   cz  = inv_z[idx];
            float   occ;
            int     s;

            float   zl;
            float   zr;
            float   zu;
            float   zd;
            float   ch;
            float   cv;

            if (cz <= 0.001f) { continue; }

            occ = 0.0f;
            zl  = inv_z[idx - step];
            zr  = inv_z[idx + step];
            zu  = inv_z[idx - w_st];
            zd  = inv_z[idx + w_st];
            ch  = ((zl + zr) * 0.5f) - cz;
            cv  = ((zu + zd) * 0.5f) - cz;

            if (ch > 0.014f && ch < 0.25f) { occ += 0.50f; }
            if (cv > 0.014f && cv < 0.25f) { occ += 0.50f; }

            if (occ > 0.0f) {

                u32     c = fb -> pixels[idx];
                int     r;
                int     g;
                int     b;

                s = (int)((1.0f - (occ * 0.44f)) * 256.0f);
                r = (((int)((c >> 16) & 0xFFu)) * s) >> 8;
                g = (((int)((c >>  8) & 0xFFu)) * s) >> 8;
                b = (((int)( c        & 0xFFu)) * s) >> 8;

                fb -> pixels[idx] = PACK_RGB(r, g, b);

            }

        }

    }

}

static void apply_bloom_pass(Framebuffer *fb, PostBuffer *pb, float intensity) {

    int     bw;
    int     bh;
    int     w;
    int     y;
    int     x;
    int     scale_i;

    bw      = pb -> bw;
    bh      = pb -> bh;
    w       = fb -> width;
    scale_i = (int)(intensity * 256.0f);

    if (scale_i <= 0) { return; }

    for (y = 0; y < bh; ++y) {

        int     sy   = y * 4;
        int     row0 = sy * w;
        int     row2 = (sy + 2) * w;

        for (x = 0; x < bw; ++x) {

            int     sx   = x * 4;
            int     ar   = 0;
            int     ag   = 0;
            int     ab   = 0;
            int     pass;

            for (pass = 0; pass < 2; ++pass) {

                int     idx  = (pass == 0) ? (row0 + sx) : (row2 + sx + 2);
                u32     c    = fb -> pixels[idx];
                int     r    = (int)((c >> 16) & 0xFFu);
                int     g    = (int)((c >>  8) & 0xFFu);
                int     b    = (int)( c        & 0xFFu);
                int     luma = ((r * 3) + (g * 6) + b) / 10;
                int     glow = pb -> glow_mask[idx];

                if (glow > 0 || luma > 185) {

                    int     boost = (glow > 0) ? 255 : ((luma - 185) * 3);

                    if (boost > 255) { boost = 255; }

                    ar += (r * boost) >> 8;
                    ag += (g * boost) >> 8;
                    ab += (b * boost) >> 8;

                }

            }

            pb -> bloom_a[(y * bw) + x] = PACK_RGB(clamp_255(ar >> 1),
                                                   clamp_255(ag >> 1),
                                                   clamp_255(ab >> 1));

        }

    }

    for (y = 0; y < bh; ++y) {

        int     row = y * bw;

        for (x = 0; x < bw; ++x) {

            int     xm2 = (x >= 2) ? x - 2 : 0;
            int     xm1 = (x >= 1) ? x - 1 : 0;
            int     xp1 = (x + 1 < bw) ? x + 1 : bw - 1;
            int     xp2 = (x + 2 < bw) ? x + 2 : bw - 1;
            u32     c0  = pb -> bloom_a[row + xm2];
            u32     c1  = pb -> bloom_a[row + xm1];
            u32     c2  = pb -> bloom_a[row + x];
            u32     c3  = pb -> bloom_a[row + xp1];
            u32     c4  = pb -> bloom_a[row + xp2];
            int     r   = (((c0 >> 16) & 0xFFu) + ((c1 >> 16) & 0xFFu) * 2 +
                           ((c2 >> 16) & 0xFFu) * 2 + ((c3 >> 16) & 0xFFu) * 2 +
                           ((c4 >> 16) & 0xFFu)) >> 3;
            int     g   = (((c0 >>  8) & 0xFFu) + ((c1 >>  8) & 0xFFu) * 2 +
                           ((c2 >>  8) & 0xFFu) * 2 + ((c3 >>  8) & 0xFFu) * 2 +
                           ((c4 >>  8) & 0xFFu)) >> 3;
            int     b   = (( c0        & 0xFFu) + ( c1        & 0xFFu) * 2 +
                           ( c2        & 0xFFu) * 2 + ( c3        & 0xFFu) * 2 +
                           ( c4        & 0xFFu)) >> 3;

            pb -> bloom_b[row + x] = PACK_RGB(r, g, b);

        }

    }

    for (y = 0; y < bh; ++y) {

        int     ym2 = (y >= 2) ? y - 2 : 0;
        int     ym1 = (y >= 1) ? y - 1 : 0;
        int     yp1 = (y + 1 < bh) ? y + 1 : bh - 1;
        int     yp2 = (y + 2 < bh) ? y + 2 : bh - 1;

        for (x = 0; x < bw; ++x) {

            u32     c0 = pb -> bloom_b[(ym2 * bw) + x];
            u32     c1 = pb -> bloom_b[(ym1 * bw) + x];
            u32     c2 = pb -> bloom_b[(y   * bw) + x];
            u32     c3 = pb -> bloom_b[(yp1 * bw) + x];
            u32     c4 = pb -> bloom_b[(yp2 * bw) + x];
            int     r  = (((c0 >> 16) & 0xFFu) + ((c1 >> 16) & 0xFFu) * 2 +
                          ((c2 >> 16) & 0xFFu) * 2 + ((c3 >> 16) & 0xFFu) * 2 +
                          ((c4 >> 16) & 0xFFu)) >> 3;
            int     g  = (((c0 >>  8) & 0xFFu) + ((c1 >>  8) & 0xFFu) * 2 +
                          ((c2 >>  8) & 0xFFu) * 2 + ((c3 >>  8) & 0xFFu) * 2 +
                          ((c4 >>  8) & 0xFFu)) >> 3;
            int     b  = (( c0        & 0xFFu) + ( c1        & 0xFFu) * 2 +
                          ( c2        & 0xFFu) * 2 + ( c3        & 0xFFu) * 2 +
                          ( c4        & 0xFFu)) >> 3;

            pb -> bloom_a[(y * bw) + x] = PACK_RGB(r, g, b);

        }

    }

    for (y = 0; y < fb -> height; ++y) {

        int     by_f = (y * 64) - 96;
        int     by0;
        int     by1;
        int     wy;
        int     iwy;
        int     row;

        if (by_f < 0) { by_f = 0; }

        by0 = by_f >> 8;
        wy  = by_f & 255;

        if (by0 >= bh - 1) {

            by0 = bh - 1;
            by1 = bh - 1;
            wy  = 0;

        } else {

            by1 = by0 + 1;

        }

        iwy = 256 - wy;
        row = y * w;

        for (x = 0; x < w; ++x) {

            int     bx_f = (x * 64) - 96;
            int     bx0;
            int     bx1;
            int     wx;
            int     iwx;
            u32     c00;
            u32     c10;
            u32     c01;
            u32     c11;
            int     br;
            int     bg;
            int     bb;
            u32     px;
            int     r;
            int     g;
            int     b;

            if (bx_f < 0) { bx_f = 0; }

            bx0 = bx_f >> 8;
            wx  = bx_f & 255;

            if (bx0 >= bw - 1) {

                bx0 = bw - 1;
                bx1 = bw - 1;
                wx  = 0;

            } else {

                bx1 = bx0 + 1;

            }

            c00 = pb -> bloom_a[(by0 * bw) + bx0];
            c10 = pb -> bloom_a[(by0 * bw) + bx1];
            c01 = pb -> bloom_a[(by1 * bw) + bx0];
            c11 = pb -> bloom_a[(by1 * bw) + bx1];

            if ((c00 | c10 | c01 | c11) == 0u) { continue; }

            iwx = 256 - wx;
            br  = ((((int)((c00 >> 16) & 0xFFu) * (iwx * iwy)) +
                    ((int)((c10 >> 16) & 0xFFu) * (wx  * iwy)) +
                    ((int)((c01 >> 16) & 0xFFu) * (iwx * wy))  +
                    ((int)((c11 >> 16) & 0xFFu) * (wx  * wy))) >> 16);
            bg  = ((((int)((c00 >>  8) & 0xFFu) * (iwx * iwy)) +
                    ((int)((c10 >>  8) & 0xFFu) * (wx  * iwy)) +
                    ((int)((c01 >>  8) & 0xFFu) * (iwx * wy))  +
                    ((int)((c11 >>  8) & 0xFFu) * (wx  * wy))) >> 16);
            bb  = ((((int)( c00        & 0xFFu) * (iwx * iwy)) +
                    ((int)( c10        & 0xFFu) * (wx  * iwy)) +
                    ((int)( c01        & 0xFFu) * (iwx * wy))  +
                    ((int)( c11        & 0xFFu) * (wx  * wy))) >> 16);

            px  = fb -> pixels[row + x];
            r   = clamp_255((int)((px >> 16) & 0xFFu) + ((br * scale_i) >> 8));
            g   = clamp_255((int)((px >>  8) & 0xFFu) + ((bg * scale_i) >> 8));
            b   = clamp_255((int)( px        & 0xFFu) + ((bb * scale_i) >> 8));

            fb -> pixels[row + x] = PACK_RGB(r, g, b);

        }

    }

}

static void apply_edge_aa(Framebuffer *fb, PostBuffer *pb) {

    int     w;
    int     h;
    int     y;
    int     x;

    w = fb -> width;
    h = fb -> height;

    memcpy(pb -> scratch, fb -> pixels, (size_t)(w * h) * sizeof(u32));

    for (y = 1; y < h - 1; ++y) {

        int     row = y * w;

        for (x = 1; x < w - 1; ++x) {

            int     idx = row + x;
            u32     cc  = pb -> scratch[idx];
            u32     cl  = pb -> scratch[idx - 1];
            u32     cr  = pb -> scratch[idx + 1];
            u32     cu  = pb -> scratch[idx - w];
            u32     cd  = pb -> scratch[idx + w];
            int     lc  = (int)((cc >> 8) & 0xFFu);
            int     ll  = (int)((cl >> 8) & 0xFFu);
            int     lr  = (int)((cr >> 8) & 0xFFu);
            int     lu  = (int)((cu >> 8) & 0xFFu);
            int     ld  = (int)((cd >> 8) & 0xFFu);
            int     dh  = ll - lr;
            int     dv  = lu - ld;
            int     max_d;

            if (dh < 0) { dh = -dh; }
            if (dv < 0) { dv = -dv; }

            max_d = (dh > dv) ? dh : dv;

            if (max_d > 38) {

                int     r = (((int)((cc >> 16) & 0xFFu) * 4) +
                             ((int)((cl >> 16) & 0xFFu)) +
                             ((int)((cr >> 16) & 0xFFu)) +
                             ((int)((cu >> 16) & 0xFFu)) +
                             ((int)((cd >> 16) & 0xFFu))) >> 3;
                int     g = ((lc * 4) + ll + lr + lu + ld) >> 3;
                int     b = (((int)(cc & 0xFFu) * 4) +
                             ((int)(cl & 0xFFu)) +
                             ((int)(cr & 0xFFu)) +
                             ((int)(cu & 0xFFu)) +
                             ((int)(cd & 0xFFu))) >> 3;

                fb -> pixels[idx] = PACK_RGB(r, g, b);

            }

        }

    }

}

static void apply_vignette_dither(Framebuffer *fb, u32 render_flags) {

    static const int g_bayer[4][4] = {

        { -4,  2, -3,  3 },
        {  4, -2,  5, -1 },
        { -2,  4, -1,  5 },
        {  3, -3,  2, -4 }

    };

    int     w;
    int     h;
    int     hw;
    int     hh;
    int     step_x;
    int     step_y;
    int     dy_fp;
    int     y;
    int     x;
    int     do_vig;
    int     do_dit;

    w      = fb -> width;
    h      = fb -> height;
    hw     = (w > 1) ? (w >> 1) : 1;
    hh     = (h > 1) ? (h >> 1) : 1;
    step_x = 65536 / hw;
    step_y = 65536 / hh;
    dy_fp  = -hh * step_y;
    do_vig = (render_flags & RENDER_FLAG_VIGNETTE) != 0u;
    do_dit = (render_flags & RENDER_FLAG_DITHER)   != 0u;

    if (!do_vig && !do_dit) { return; }

    for (y = 0; y < h; ++y) {

        int     dy    = dy_fp >> 8;
        int     dy2   = (dy * dy) >> 8;
        int     dx_fp = -hw * step_x;
        int     row   = y * w;

        dy_fp += step_y;

        for (x = 0; x < w; ++x) {

            int     vig = 256;
            u32     c;
            int     r;
            int     g;
            int     b;

            if (do_vig) {

                int     dx = dx_fp >> 8;
                int     r2 = ((dx * dx) >> 8) + dy2;

                dx_fp += step_x;
                vig    = 256 - ((r2 * 41) >> 8);

                if (vig < 160) { vig = 160; }

                if (vig >= 254 && !do_dit) { continue; }

            }

            c = fb -> pixels[row + x];
            r = (int)((c >> 16) & 0xFFu);
            g = (int)((c >>  8) & 0xFFu);
            b = (int)( c        & 0xFFu);

            if (do_vig && vig < 254) {

                r = (r * vig) >> 8;
                g = (g * vig) >> 8;
                b = (b * vig) >> 8;

            }

            if (do_dit) {

                int     d = g_bayer[y & 3][x & 3];

                r = clamp_255(r + d);
                g = clamp_255(g + d);
                b = clamp_255(b + d);

            }

            fb -> pixels[row + x] = PACK_RGB(r, g, b);

        }

    }

}

void post_apply(Framebuffer *fb,
                const float *inv_z,
                PostBuffer *pb,
                u32 render_flags,
                float bloom_intensity) {

    if (!fb || !fb -> pixels || !pb) { return; }

    if ((render_flags & RENDER_FLAG_SSAO) != 0u && inv_z) {

        apply_ssao_pass(fb, inv_z);

    }

    if ((render_flags & RENDER_FLAG_BLOOM) != 0u) {

        apply_bloom_pass(fb, pb, bloom_intensity);

    }

    if ((render_flags & RENDER_FLAG_EDGEAA) != 0u) {

        apply_edge_aa(fb, pb);

    }

    apply_vignette_dither(fb, render_flags);

}

void shader_render_skybox(Framebuffer *fb,
                          const float *inv_z,
                          float yaw,
                          float pitch,
                          float fov_deg,
                          Vec3 sun_dir,
                          u32 sky_top,
                          u32 sky_horizon) {

    int     w;
    int     h;
    int     y;
    int     x;
    float   tan_half;
    float   aspect;
    float   sin_y;
    float   cos_y;
    float   sin_p;
    float   cos_p;
    int     tr;
    int     tg;
    int     tb;
    int     hr;
    int     hg;
    int     hb;

    if (!fb || !fb -> pixels) { return; }

    w        = fb -> width;
    h        = fb -> height;
    tan_half = (float)tan((double)DEG2RAD(fov_deg * 0.5f));
    aspect   = (float)w / (float)h;
    sin_y    = (float)sin((double)yaw);
    cos_y    = (float)cos((double)yaw);
    sin_p    = (float)sin((double)pitch);
    cos_p    = (float)cos((double)pitch);
    sun_dir  = v3_norm(sun_dir);

    tr       = (int)((sky_top     >> 16) & 0xFFu);
    tg       = (int)((sky_top     >>  8) & 0xFFu);
    tb       = (int)( sky_top            & 0xFFu);
    hr       = (int)((sky_horizon >> 16) & 0xFFu);
    hg       = (int)((sky_horizon >>  8) & 0xFFu);
    hb       = (int)( sky_horizon        & 0xFFu);

    for (y = 0; y < h; ++y) {

        float   ndc_y = (1.0f - (2.0f * ((float)y + 0.5f) / (float)h)) * tan_half;
        int     row   = y * w;

        for (x = 0; x < w; ++x) {

            int     idx   = row + x;
            float   ndc_x;
            Vec3    vx;
            float   py;
            float   pz;
            float   wx;
            float   wz;
            Vec3    dir;
            float   t;
            float   sun_d;
            int     r;
            int     g;
            int     b;

            if (inv_z && inv_z[idx] > 0.0f) { continue; }

            ndc_x = ((2.0f * ((float)x + 0.5f) / (float)w) - 1.0f) * tan_half * aspect;
            vx    = v3_make(ndc_x, ndc_y, 1.0f);
            py    = (vx.y * cos_p) + (vx.z * sin_p);
            pz    = (-vx.y * sin_p) + (vx.z * cos_p);
            wx    = (vx.x * cos_y) + (pz * sin_y);
            wz    = (-vx.x * sin_y) + (pz * cos_y);
            dir   = fast_norm(v3_make(wx, py, wz));
            t     = clamp_01(dir.y * 1.4f);
            sun_d = v3_dot(dir, sun_dir);

            r = hr + (int)((float)(tr - hr) * t);
            g = hg + (int)((float)(tg - hg) * t);
            b = hb + (int)((float)(tb - hb) * t);

            if (sun_d > 0.92f) {

                float   halo = (sun_d - 0.92f) / 0.08f;
                int     glow = (int)(halo * halo * 180.0f);

                if (sun_d > 0.992f) { glow = 255; }

                r = clamp_255(r + glow);
                g = clamp_255(g + (int)((float)glow * 0.92f));
                b = clamp_255(b + (int)((float)glow * 0.70f));

            }

            fb -> pixels[idx] = PACK_RGB(r, g, b);

        }

    }

}
