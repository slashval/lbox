#include    "world.h"
#include    <ctype.h>
#include    <math.h>
#include    <stdio.h>
#include    <stdlib.h>
#include    <string.h>

static void str_copy_w(char *dst, int dst_size, const char *src) {

    int     i;

    if (!dst || dst_size <= 0) { return; }

    if (!src) {

        dst[0] = '\0';

        return;

    }

    for (i = 0; i + 1 < dst_size && src[i] != '\0'; ++i) { dst[i] = src[i]; }

    dst[i] = '\0';

}

static int str_icmp_w(const char *a, const char *b) {

    while (*a && *b) {

        int     ca = tolower((unsigned char)*a);
        int     cb = tolower((unsigned char)*b);

        if (ca != cb) { return ca - cb; }

        ++a;
        ++b;

    }

    return tolower((unsigned char)*a) - tolower((unsigned char)*b);

}

static int str_starts_with(const char *s, const char *prefix) {

    size_t  plen;

    if (!s || !prefix) { return 0; }

    plen = strlen(prefix);

    return strncmp(s, prefix, plen) == 0;

}

static u32 parse_color_hex(const char *s, u32 fallback) {

    unsigned int    v;

    if (!s) { return fallback; }

    if (*s == '#') { ++s; }

    if (sscanf(s, "%x", &v) == 1) { return (u32)v & 0x00FFFFFFu; }

    return fallback;

}

static int clamp_byte_w(int v) {

    if (v < 0)   { return 0; }
    if (v > 255) { return 255; }

    return v;

}

static ShaderType parse_shader_name(const char *s) {

    if (!s)                                { return SHADER_STANDARD; }
    if (str_icmp_w(s, "emissive")    == 0) { return SHADER_EMISSIVE; }
    if (str_icmp_w(s, "water")       == 0) { return SHADER_WATER; }
    if (str_icmp_w(s, "hologram")    == 0) { return SHADER_HOLOGRAM; }
    if (str_icmp_w(s, "metal_gloss") == 0) { return SHADER_METAL_GLOSS; }
    if (str_icmp_w(s, "gloss")       == 0) { return SHADER_METAL_GLOSS; }
    if (str_icmp_w(s, "custom0")     == 0) { return SHADER_CUSTOM_0; }
    if (str_icmp_w(s, "custom1")     == 0) { return SHADER_CUSTOM_1; }

    return SHADER_STANDARD;

}

static int parse_ramp_dir(const char *s) {

    if (!s)                       { return 0; }
    if (strcmp(s, "+x") == 0)     { return 0; }
    if (strcmp(s, "-x") == 0)     { return 1; }
    if (strcmp(s, "+z") == 0)     { return 2; }
    if (strcmp(s, "-z") == 0)     { return 3; }
    if (str_icmp_w(s, "px") == 0) { return 0; }
    if (str_icmp_w(s, "nx") == 0) { return 1; }
    if (str_icmp_w(s, "pz") == 0) { return 2; }
    if (str_icmp_w(s, "nz") == 0) { return 3; }

    return atoi(s) & 3;

}

static int split_spec(const char *spec, char parts[5][64]) {

    int     count;
    int     i;
    int     len;

    for (i = 0; i < 5; ++i) { parts[i][0] = '\0'; }

    if (!spec) { return 0; }

    count = 0;
    len   = 0;

    while (*spec && count < 5) {

        if (*spec == ':') {

            parts[count][len] = '\0';
            ++count;
            len = 0;

        } else {

            if (len < 63) { parts[count][len++] = *spec; }

        }

        ++spec;

    }

    if (count < 5) {

        parts[count][len] = '\0';
        ++count;

    }

    return count;

}

static int load_texture_spec(Texture *tex,
                             const char *spec,
                             const PkgArchive *pkg,
                             int fallback_wall) {

    char    parts[5][64];
    int     nparts;
    int     size;

    if (!tex) { return 0; }

    memset(tex, 0, sizeof(*tex));

    if (spec && str_starts_with(spec, "asset:") && pkg) {

        const PkgEntry *ent = pkg_find(pkg, spec + 6);

        if (ent && tex_load_bmp24_mem(tex, ent -> data, ent -> size)) { return 1; }

    }

    if (spec && pkg) {

        size_t  slen = strlen(spec);

        if (slen >= 4 &&
            (strcmp(spec + slen - 4, ".bmp") == 0 ||
             strcmp(spec + slen - 4, ".BMP") == 0)) {

            const PkgEntry *ent = pkg_find(pkg, spec);

            if (ent && tex_load_bmp24_mem(tex, ent -> data, ent -> size)) { return 1; }

        }

    }

    nparts = split_spec(spec, parts);
    size   = (nparts >= 2 && atoi(parts[1]) > 0) ? atoi(parts[1]) : 128;

    if (size < 16)  { size = 16; }
    if (size > 256) { size = 256; }

    if (strcmp(parts[0], "brick") == 0) {

        return tex_make_brick(tex, size);

    } else if (strcmp(parts[0], "stone") == 0) {

        u32     col = (nparts >= 3) ? parse_color_hex(parts[2], PACK_RGB(120, 116, 110))
                                    : PACK_RGB(120, 116, 110);

        return tex_make_stone(tex, size, col);

    } else if (strcmp(parts[0], "metal") == 0) {

        u32     col = (nparts >= 3) ? parse_color_hex(parts[2], PACK_RGB(86, 104, 122))
                                    : PACK_RGB(86, 104, 122);

        return tex_make_metal(tex, size, col);

    } else if (strcmp(parts[0], "wood") == 0) {

        u32     col = (nparts >= 3) ? parse_color_hex(parts[2], PACK_RGB(132, 92, 54))
                                    : PACK_RGB(132, 92, 54);

        return tex_make_wood(tex, size, col);

    } else if (strcmp(parts[0], "tech") == 0) {

        u32     c0 = (nparts >= 3) ? parse_color_hex(parts[2], PACK_RGB(60, 74, 90))
                                   : PACK_RGB(60, 74, 90);
        u32     c1 = (nparts >= 4) ? parse_color_hex(parts[3], PACK_RGB(40, 210, 255))
                                   : PACK_RGB(40, 210, 255);

        return tex_make_tech(tex, size, c0, c1);

    } else if (strcmp(parts[0], "water") == 0) {

        u32     col = (nparts >= 3) ? parse_color_hex(parts[2], PACK_RGB(30, 96, 148))
                                    : PACK_RGB(30, 96, 148);

        return tex_make_water(tex, size, col);

    } else if (strcmp(parts[0], "checker") == 0) {

        u32     c0 = (nparts >= 3) ? parse_color_hex(parts[2], PACK_RGB(48, 52, 58))
                                   : PACK_RGB(48, 52, 58);
        u32     c1 = (nparts >= 4) ? parse_color_hex(parts[3], PACK_RGB(34, 38, 44))
                                   : PACK_RGB(34, 38, 44);

        return tex_make_checker(tex, size, c0, c1);

    }

    if (fallback_wall) { return tex_make_brick(tex, 128); }

    return tex_make_checker(tex, 128, PACK_RGB(48, 52, 58), PACK_RGB(34, 38, 44));

}

static int add_collider(World *w,
                        ColliderType type,
                        AABB3 bounds,
                        int ramp_dir,
                        int solid) {

    if (!w) { return -1; }

    if (w -> col_count >= w -> col_cap) {

        int             nc = (w -> col_cap > 0) ? (w -> col_cap * 2) : 64;
        WorldCollider  *p  = (WorldCollider *)realloc(w -> colliders,
                                                      (size_t)nc * sizeof(WorldCollider));

        if (!p) { return -1; }

        w -> colliders = p;
        w -> col_cap   = nc;

    }

    w -> colliders[w -> col_count].type     = type;
    w -> colliders[w -> col_count].bounds   = bounds;
    w -> colliders[w -> col_count].ramp_dir = ramp_dir;
    w -> colliders[w -> col_count].solid    = solid;

    return w -> col_count++;

}

static void compute_surface_basis(WorldSurface *s) {

    Vec3    e1;
    Vec3    e2;
    float   du1;
    float   dv1;
    float   du2;
    float   dv2;
    float   det;
    int     nverts;
    int     i;
    Vec3    sum;

    e1     = v3_sub(s -> v[1], s -> v[0]);
    e2     = v3_sub(s -> v[2], s -> v[0]);
    s -> normal = v3_norm(v3_cross(e1, e2));

    du1 = s -> u[1]  - s -> u[0];
    dv1 = s -> vt[1] - s -> vt[0];
    du2 = s -> u[2]  - s -> u[0];
    dv2 = s -> vt[2] - s -> vt[0];
    det = (du1 * dv2) - (du2 * dv1);

    if (det > -0.00001f && det < 0.00001f) {

        Vec3    up = (fabs((double)s -> normal.y) > 0.9)
                     ? v3_make(0.0f, 0.0f, 1.0f)
                     : v3_make(0.0f, 1.0f, 0.0f);

        s -> tangent   = v3_norm(v3_cross(up, s -> normal));
        s -> bitangent = v3_norm(v3_cross(s -> normal, s -> tangent));

    } else {

        float   inv_det = 1.0f / det;

        s -> tangent   = v3_norm(v3_scale(v3_sub(v3_scale(e1, dv2),
                                                 v3_scale(e2, dv1)),
                                          inv_det));
        s -> bitangent = v3_norm(v3_scale(v3_sub(v3_scale(e2, du1),
                                                 v3_scale(e1, du2)),
                                          inv_det));

    }

    nverts       = s -> is_tri ? 3 : 4;
    s -> bounds  = aabb_make(s -> v[0], s -> v[0]);
    sum          = v3_make(0.0f, 0.0f, 0.0f);

    for (i = 0; i < nverts; ++i) {

        s -> bounds.min = v3_min(s -> bounds.min, s -> v[i]);
        s -> bounds.max = v3_max(s -> bounds.max, s -> v[i]);
        sum             = v3_add(sum, s -> v[i]);

    }

    s -> center = v3_scale(sum, 1.0f / (float)nverts);

}

static int alloc_surface(World *w) {

    if (!w) { return -1; }

    if (w -> surf_count >= w -> surf_cap) {

        int             nc = (w -> surf_cap > 0) ? (w -> surf_cap * 2) : 128;
        WorldSurface   *p  = (WorldSurface *)realloc(w -> surfs,
                                                     (size_t)nc * sizeof(WorldSurface));

        if (!p) { return -1; }

        w -> surfs    = p;
        w -> surf_cap = nc;

    }

    memset(&w -> surfs[w -> surf_count], 0, sizeof(WorldSurface));

    return w -> surf_count++;

}

int world_register_tex(World *w,
                       const PkgArchive *pkg,
                       const char *name,
                       const char *spec,
                       ShaderType shader,
                       u32 tint) {

    int             idx;
    WorldTexSlot   *slot;

    if (!w || !name) { return 0; }

    idx = -1;

    {

        int     i;

        for (i = 0; i < w -> tex_count; ++i) {

            if (str_icmp_w(w -> textures[i].name, name) == 0) {

                idx = i;
                break;

            }

        }

    }

    if (idx < 0) {

        if (w -> tex_count >= WORLD_MAX_TEX) { return 0; }

        idx = w -> tex_count++;

    } else {

        tex_free(&w -> textures[idx].tex);

    }

    slot = &w -> textures[idx];
    str_copy_w(slot -> name, sizeof(slot -> name), name);
    slot -> default_shader = shader;
    slot -> tint           = tint;

    if (!load_texture_spec(&slot -> tex, spec, pkg, 1)) { return -1; }

    return idx;

}

int world_find_tex(const World *w, const char *name_or_id) {

    int     i;

    if (!w || !name_or_id || w -> tex_count <= 0) { return 0; }

    for (i = 0; i < w -> tex_count; ++i) {

        if (str_icmp_w(w -> textures[i].name, name_or_id) == 0) { return i; }

    }

    if (isdigit((unsigned char)name_or_id[0])) {

        int     id = atoi(name_or_id);

        if (id >= 0 && id < w -> tex_count) { return id; }

    }

    return 0;

}

int world_add_quad(World *w,
                   Vec3 a,
                   Vec3 b,
                   Vec3 c,
                   Vec3 d,
                   float u0,
                   float v0,
                   float u1,
                   float v1,
                   int tex_id,
                   ShaderType shader,
                   int cast_shadow) {

    int             idx;
    WorldSurface   *s;
    ShaderType      sh;

    if (!w) { return -1; }

    if (tex_id < 0 || tex_id >= w -> tex_count) { tex_id = 0; }

    idx = alloc_surface(w);

    if (idx < 0) { return -1; }

    s              = &w -> surfs[idx];
    s -> v[0]      = a;
    s -> v[1]      = b;
    s -> v[2]      = c;
    s -> v[3]      = d;
    s -> u[0]      = u0; s -> vt[0] = v0;
    s -> u[1]      = u0; s -> vt[1] = v1;
    s -> u[2]      = u1; s -> vt[2] = v1;
    s -> u[3]      = u1; s -> vt[3] = v0;
    s -> ao[0]     = 1.0f;
    s -> ao[1]     = 1.0f;
    s -> ao[2]     = 1.0f;
    s -> ao[3]     = 1.0f;
    s -> is_tri    = 0;
    s -> tex_id    = tex_id;
    s -> cast_shadow = cast_shadow;

    sh = (shader != SHADER_STANDARD)
         ? shader
         : (w -> tex_count > 0 ? w -> textures[tex_id].default_shader : SHADER_STANDARD);

    s -> mat = shader_default_material(sh);

    if (w -> tex_count > 0 && w -> textures[tex_id].tint != 0u) {

        s -> mat.tint = w -> textures[tex_id].tint;

    }

    compute_surface_basis(s);

    return idx;

}

int world_add_tri(World *w,
                  Vec3 a,
                  Vec3 b,
                  Vec3 c,
                  float u0,
                  float v0,
                  float u1,
                  float v1,
                  float u2,
                  float v2,
                  int tex_id,
                  ShaderType shader,
                  int cast_shadow) {

    int             idx;
    WorldSurface   *s;
    ShaderType      sh;

    if (!w) { return -1; }

    if (tex_id < 0 || tex_id >= w -> tex_count) { tex_id = 0; }

    idx = alloc_surface(w);

    if (idx < 0) { return -1; }

    s              = &w -> surfs[idx];
    s -> v[0]      = a;
    s -> v[1]      = b;
    s -> v[2]      = c;
    s -> v[3]      = c;
    s -> u[0]      = u0; s -> vt[0] = v0;
    s -> u[1]      = u1; s -> vt[1] = v1;
    s -> u[2]      = u2; s -> vt[2] = v2;
    s -> ao[0]     = 1.0f;
    s -> ao[1]     = 1.0f;
    s -> ao[2]     = 1.0f;
    s -> is_tri    = 1;
    s -> tex_id    = tex_id;
    s -> cast_shadow = cast_shadow;

    sh = (shader != SHADER_STANDARD)
         ? shader
         : (w -> tex_count > 0 ? w -> textures[tex_id].default_shader : SHADER_STANDARD);

    s -> mat = shader_default_material(sh);

    if (w -> tex_count > 0 && w -> textures[tex_id].tint != 0u) {

        s -> mat.tint = w -> textures[tex_id].tint;

    }

    compute_surface_basis(s);

    return idx;

}

int world_add_box(World *w,
                  Vec3 bmin,
                  Vec3 bmax,
                  int tex_id,
                  float us,
                  float vs,
                  int add_col) {

    AABB3   box;
    float   dx;
    float   dy;
    float   dz;
    int     first;

    if (!w) { return -1; }

    box   = aabb_make(bmin, bmax);
    dx    = (box.max.x - box.min.x) * us;
    dy    = (box.max.y - box.min.y) * vs;
    dz    = (box.max.z - box.min.z) * us;
    first = w -> surf_count;

    world_add_quad(w,
                   v3_make(box.min.x, box.max.y, box.min.z),
                   v3_make(box.min.x, box.max.y, box.max.z),
                   v3_make(box.max.x, box.max.y, box.max.z),
                   v3_make(box.max.x, box.max.y, box.min.z),
                   0.0f, 0.0f, dx, (box.max.z - box.min.z) * vs,
                   tex_id, SHADER_STANDARD, 1);

    world_add_quad(w,
                   v3_make(box.min.x, box.min.y, box.min.z),
                   v3_make(box.max.x, box.min.y, box.min.z),
                   v3_make(box.max.x, box.min.y, box.max.z),
                   v3_make(box.min.x, box.min.y, box.max.z),
                   0.0f, 0.0f, dx, (box.max.z - box.min.z) * vs,
                   tex_id, SHADER_STANDARD, 1);

    world_add_quad(w,
                   v3_make(box.max.x, box.max.y, box.min.z),
                   v3_make(box.max.x, box.min.y, box.min.z),
                   v3_make(box.min.x, box.min.y, box.min.z),
                   v3_make(box.min.x, box.max.y, box.min.z),
                   0.0f, 0.0f, dx, dy,
                   tex_id, SHADER_STANDARD, 1);

    world_add_quad(w,
                   v3_make(box.min.x, box.max.y, box.max.z),
                   v3_make(box.min.x, box.min.y, box.max.z),
                   v3_make(box.max.x, box.min.y, box.max.z),
                   v3_make(box.max.x, box.max.y, box.max.z),
                   0.0f, 0.0f, dx, dy,
                   tex_id, SHADER_STANDARD, 1);

    world_add_quad(w,
                   v3_make(box.min.x, box.max.y, box.min.z),
                   v3_make(box.min.x, box.min.y, box.min.z),
                   v3_make(box.min.x, box.min.y, box.max.z),
                   v3_make(box.min.x, box.max.y, box.max.z),
                   0.0f, 0.0f, dz, dy,
                   tex_id, SHADER_STANDARD, 1);

    world_add_quad(w,
                   v3_make(box.max.x, box.max.y, box.max.z),
                   v3_make(box.max.x, box.min.y, box.max.z),
                   v3_make(box.max.x, box.min.y, box.min.z),
                   v3_make(box.max.x, box.max.y, box.min.z),
                   0.0f, 0.0f, dz, dy,
                   tex_id, SHADER_STANDARD, 1);

    if (add_col) { return add_collider(w, COL_BOX, box, 0, 1); }

    return first;

}

int world_add_ramp(World *w,
                   Vec3 bmin,
                   Vec3 bmax,
                   int ramp_dir,
                   int tex_id,
                   float us,
                   float vs) {

    AABB3   box;
    float   x0;
    float   y0;
    float   z0;
    float   x1;
    float   y1;
    float   z1;
    float   dx;
    float   dy;
    float   dz;

    if (!w) { return -1; }

    box = aabb_make(bmin, bmax);
    x0  = box.min.x; y0 = box.min.y; z0 = box.min.z;
    x1  = box.max.x; y1 = box.max.y; z1 = box.max.z;
    dx  = (x1 - x0) * us;
    dy  = (y1 - y0) * vs;
    dz  = (z1 - z0) * us;

    world_add_quad(w,
                   v3_make(x0, y0, z0),
                   v3_make(x1, y0, z0),
                   v3_make(x1, y0, z1),
                   v3_make(x0, y0, z1),
                   0.0f, 0.0f, dx, (z1 - z0) * vs,
                   tex_id, SHADER_STANDARD, 1);

    if (ramp_dir == 0) {

        world_add_quad(w,
                       v3_make(x0, y0, z0),
                       v3_make(x0, y0, z1),
                       v3_make(x1, y1, z1),
                       v3_make(x1, y1, z0),
                       0.0f, 0.0f, dx, (z1 - z0) * vs,
                       tex_id, SHADER_STANDARD, 1);

        world_add_quad(w,
                       v3_make(x1, y1, z1),
                       v3_make(x1, y0, z1),
                       v3_make(x1, y0, z0),
                       v3_make(x1, y1, z0),
                       0.0f, 0.0f, dz, dy,
                       tex_id, SHADER_STANDARD, 1);

        world_add_tri(w,
                      v3_make(x1, y1, z0),
                      v3_make(x1, y0, z0),
                      v3_make(x0, y0, z0),
                      0.0f, 0.0f, 0.0f, dy, dx, dy,
                      tex_id, SHADER_STANDARD, 1);

        world_add_tri(w,
                      v3_make(x0, y0, z1),
                      v3_make(x1, y0, z1),
                      v3_make(x1, y1, z1),
                      0.0f, dy, dx, dy, dx, 0.0f,
                      tex_id, SHADER_STANDARD, 1);

    } else if (ramp_dir == 1) {

        world_add_quad(w,
                       v3_make(x0, y1, z0),
                       v3_make(x0, y1, z1),
                       v3_make(x1, y0, z1),
                       v3_make(x1, y0, z0),
                       0.0f, 0.0f, dx, (z1 - z0) * vs,
                       tex_id, SHADER_STANDARD, 1);

        world_add_quad(w,
                       v3_make(x0, y1, z0),
                       v3_make(x0, y0, z0),
                       v3_make(x0, y0, z1),
                       v3_make(x0, y1, z1),
                       0.0f, 0.0f, dz, dy,
                       tex_id, SHADER_STANDARD, 1);

        world_add_tri(w,
                      v3_make(x1, y0, z0),
                      v3_make(x0, y0, z0),
                      v3_make(x0, y1, z0),
                      0.0f, dy, dx, dy, dx, 0.0f,
                      tex_id, SHADER_STANDARD, 1);

        world_add_tri(w,
                      v3_make(x0, y1, z1),
                      v3_make(x0, y0, z1),
                      v3_make(x1, y0, z1),
                      0.0f, 0.0f, 0.0f, dy, dx, dy,
                      tex_id, SHADER_STANDARD, 1);

    } else if (ramp_dir == 2) {

        world_add_quad(w,
                       v3_make(x0, y0, z0),
                       v3_make(x0, y1, z1),
                       v3_make(x1, y1, z1),
                       v3_make(x1, y0, z0),
                       0.0f, 0.0f, dx, (z1 - z0) * vs,
                       tex_id, SHADER_STANDARD, 1);

        world_add_quad(w,
                       v3_make(x0, y1, z1),
                       v3_make(x0, y0, z1),
                       v3_make(x1, y0, z1),
                       v3_make(x1, y1, z1),
                       0.0f, 0.0f, dx, dy,
                       tex_id, SHADER_STANDARD, 1);

        world_add_tri(w,
                      v3_make(x0, y0, z0),
                      v3_make(x0, y0, z1),
                      v3_make(x0, y1, z1),
                      0.0f, dy, dz, dy, dz, 0.0f,
                      tex_id, SHADER_STANDARD, 1);

        world_add_tri(w,
                      v3_make(x1, y1, z1),
                      v3_make(x1, y0, z1),
                      v3_make(x1, y0, z0),
                      0.0f, 0.0f, 0.0f, dy, dz, dy,
                      tex_id, SHADER_STANDARD, 1);

    } else {

        world_add_quad(w,
                       v3_make(x0, y1, z0),
                       v3_make(x0, y0, z1),
                       v3_make(x1, y0, z1),
                       v3_make(x1, y1, z0),
                       0.0f, 0.0f, dx, (z1 - z0) * vs,
                       tex_id, SHADER_STANDARD, 1);

        world_add_quad(w,
                       v3_make(x1, y1, z0),
                       v3_make(x1, y0, z0),
                       v3_make(x0, y0, z0),
                       v3_make(x0, y1, z0),
                       0.0f, 0.0f, dx, dy,
                       tex_id, SHADER_STANDARD, 1);

        world_add_tri(w,
                      v3_make(x0, y1, z0),
                      v3_make(x0, y0, z0),
                      v3_make(x0, y0, z1),
                      0.0f, 0.0f, 0.0f, dy, dz, dy,
                      tex_id, SHADER_STANDARD, 1);

        world_add_tri(w,
                      v3_make(x1, y0, z1),
                      v3_make(x1, y0, z0),
                      v3_make(x1, y1, z0),
                      0.0f, dy, dz, dy, dz, 0.0f,
                      tex_id, SHADER_STANDARD, 1);

    }

    return add_collider(w, COL_RAMP, box, ramp_dir, 1);

}

int world_add_stairs(World *w,
                     Vec3 bmin,
                     Vec3 bmax,
                     int steps,
                     int ramp_dir,
                     int tex_id) {

    AABB3   box;
    int     i;
    float   dx;
    float   dy;
    float   dz;

    if (!w) { return -1; }

    if (steps < 2)  { steps = 2; }
    if (steps > 32) { steps = 32; }

    box = aabb_make(bmin, bmax);
    dx  = box.max.x - box.min.x;
    dy  = box.max.y - box.min.y;
    dz  = box.max.z - box.min.z;

    for (i = 0; i < steps; ++i) {

        float   t0 = (float)i / (float)steps;
        float   t1 = (float)(i + 1) / (float)steps;
        Vec3    smin;
        Vec3    smax;

        smin.y = box.min.y;
        smax.y = box.min.y + (dy * t1);

        if (ramp_dir == 0) {

            smin.x = box.min.x + (dx * t0);
            smax.x = box.min.x + (dx * t1);
            smin.z = box.min.z;
            smax.z = box.max.z;

        } else if (ramp_dir == 1) {

            smin.x = box.max.x - (dx * t1);
            smax.x = box.max.x - (dx * t0);
            smin.z = box.min.z;
            smax.z = box.max.z;

        } else if (ramp_dir == 2) {

            smin.x = box.min.x;
            smax.x = box.max.x;
            smin.z = box.min.z + (dz * t0);
            smax.z = box.min.z + (dz * t1);

        } else {

            smin.x = box.min.x;
            smax.x = box.max.x;
            smin.z = box.max.z - (dz * t1);
            smax.z = box.max.z - (dz * t0);

        }

        world_add_box(w, smin, smax, tex_id, 0.5f, 0.5f, 1);

    }

    return 1;

}

int world_add_pillar(World *w,
                     Vec3 base_center,
                     float radius,
                     float height,
                     int sides,
                     int tex_id) {

    int     i;
    float   y0;
    float   y1;
    Vec3    top_c;
    Vec3    bot_c;
    AABB3   cbox;

    if (!w || radius <= 0.05f || height <= 0.05f) { return -1; }

    if (sides < 4)  { sides = 4; }
    if (sides > 16) { sides = 16; }

    y0    = base_center.y;
    y1    = y0 + height;
    top_c = v3_make(base_center.x, y1, base_center.z);
    bot_c = v3_make(base_center.x, y0, base_center.z);

    for (i = 0; i < sides; ++i) {

        float   a0 = ((float)i / (float)sides) * (PI * 2.0f);
        float   a1 = ((float)(i + 1) / (float)sides) * (PI * 2.0f);
        float   x0 = base_center.x + ((float)cos((double)a0) * radius);
        float   z0 = base_center.z + ((float)sin((double)a0) * radius);
        float   x1 = base_center.x + ((float)cos((double)a1) * radius);
        float   z1 = base_center.z + ((float)sin((double)a1) * radius);

        world_add_quad(w,
                       v3_make(x1, y1, z1),
                       v3_make(x1, y0, z1),
                       v3_make(x0, y0, z0),
                       v3_make(x0, y1, z0),
                       0.0f,
                       0.0f,
                       1.0f,
                       height * 0.5f,
                       tex_id,
                       SHADER_STANDARD,
                       1);

        world_add_tri(w,
                      top_c,
                      v3_make(x1, y1, z1),
                      v3_make(x0, y1, z0),
                      0.5f, 0.5f,
                      0.5f + ((float)cos((double)a1) * 0.5f),
                      0.5f + ((float)sin((double)a1) * 0.5f),
                      0.5f + ((float)cos((double)a0) * 0.5f),
                      0.5f + ((float)sin((double)a0) * 0.5f),
                      tex_id,
                      SHADER_STANDARD,
                      1);

        world_add_tri(w,
                      bot_c,
                      v3_make(x0, y0, z0),
                      v3_make(x1, y0, z1),
                      0.5f, 0.5f,
                      0.5f + ((float)cos((double)a0) * 0.5f),
                      0.5f + ((float)sin((double)a0) * 0.5f),
                      0.5f + ((float)cos((double)a1) * 0.5f),
                      0.5f + ((float)sin((double)a1) * 0.5f),
                      tex_id,
                      SHADER_STANDARD,
                      1);

    }

    cbox = aabb_make(v3_make(base_center.x - (radius * 0.88f), y0, base_center.z - (radius * 0.88f)),
                     v3_make(base_center.x + (radius * 0.88f), y1, base_center.z + (radius * 0.88f)));

    return add_collider(w, COL_BOX, cbox, 0, 1);

}

int world_add_light(World *w,
                    Vec3 pos,
                    float r,
                    float g,
                    float b,
                    float radius,
                    float intensity,
                    int style) {

    int         idx;
    DynLight   *dl;

    if (!w || w -> light_count >= WORLD_MAX_LIGHTS) { return -1; }

    idx = w -> light_count++;
    dl  = &w -> lights[idx];

    memset(dl, 0, sizeof(*dl));
    dl -> pos       = pos;
    dl -> r         = r;
    dl -> g         = g;
    dl -> b         = b;
    dl -> radius    = radius;
    dl -> intensity = intensity;
    dl -> style     = style;
    dl -> active    = 1;

    w -> light_base_int[idx] = intensity;

    return idx;

}

int world_add_entity(World *w,
                     EntityType type,
                     Vec3 pos,
                     float radius,
                     u32 color) {

    int             idx;
    WorldEntity    *ent;

    if (!w || w -> entity_count >= WORLD_MAX_ENTITIES) { return -1; }

    idx = w -> entity_count++;
    ent = &w -> entities[idx];

    memset(ent, 0, sizeof(*ent));
    ent -> type       = type;
    ent -> pos        = pos;
    ent -> base_pos   = pos;
    ent -> radius     = radius;
    ent -> color      = color;
    ent -> active     = 1;
    ent -> col_idx    = -1;
    ent -> surf_start = -1;
    ent -> light_idx  = -1;

        if (type == ENT_CRYSTAL) {

        ++w -> items_total;
        ent -> light_idx = world_add_light(w,
                                           v3_add(pos, v3_make(0.0f, 0.7f, 0.0f)),
                                           0.25f, 0.85f, 1.0f,
                                           4.8f, 0.75f, 2);

    } else if (type == ENT_GOAL) {

        ent -> light_idx = world_add_light(w,
                                           v3_add(pos, v3_make(0.0f, 1.0f, 0.0f)),
                                           1.0f, 0.80f, 0.25f,
                                           6.5f, 0.95f, 2);

    } else if (type == ENT_JUMPPAD) {

        ent -> light_idx = world_add_light(w,
                                           v3_add(pos, v3_make(0.0f, 0.6f, 0.0f)),
                                           0.20f, 0.92f, 1.0f,
                                           4.5f, 0.80f, 2);

    } else if (type == ENT_TELEPORTER) {

        ent -> light_idx = world_add_light(w,
                                           v3_add(pos, v3_make(0.0f, 1.0f, 0.0f)),
                                           0.85f, 0.35f, 1.0f,
                                           5.0f, 0.85f, 2);

    }

    return idx;

}

static int build_bvh_recursive(World *w, int start, int count) {

    int             node_idx;
    WorldBvhNode   *node;
    AABB3           bounds;
    int             i;
    int             axis;
    float           ext_x;
    float           ext_y;
    float           ext_z;
    float           mid;
    int             split;

    node_idx = w -> bvh_count++;
    node     = &w -> bvh_nodes[node_idx];
    bounds   = w -> surfs[w -> bvh_indices[start]].bounds;

    for (i = 1; i < count; ++i) {

        bounds = aabb_merge(bounds, w -> surfs[w -> bvh_indices[start + i]].bounds);

    }

    node -> bounds = bounds;
    node -> left   = -1;
    node -> right  = -1;
    node -> first  = start;
    node -> count  = count;

    if (count <= 4) { return node_idx; }

    ext_x = bounds.max.x - bounds.min.x;
    ext_y = bounds.max.y - bounds.min.y;
    ext_z = bounds.max.z - bounds.min.z;

    axis  = 0;

    if (ext_y > ext_x && ext_y >= ext_z) { axis = 1; }
    if (ext_z > ext_x && ext_z >  ext_y) { axis = 2; }

    mid   = (axis == 0) ? (bounds.min.x + bounds.max.x) * 0.5f :
            (axis == 1) ? (bounds.min.y + bounds.max.y) * 0.5f :
                          (bounds.min.z + bounds.max.z) * 0.5f;

    split = start;

    for (i = start; i < start + count; ++i) {

        Vec3    c = w -> surfs[w -> bvh_indices[i]].center;
        float   v = (axis == 0) ? c.x : (axis == 1) ? c.y : c.z;

        if (v < mid) {

            int     tmp = w -> bvh_indices[i];

            w -> bvh_indices[i]     = w -> bvh_indices[split];
            w -> bvh_indices[split] = tmp;
            ++split;

        }

    }

    if (split == start || split == start + count) { split = start + (count / 2); }

    node -> count = 0;
    node -> left  = build_bvh_recursive(w, start, split - start);
    node -> right = build_bvh_recursive(w, split, (start + count) - split);

    return node_idx;

}

static int bvh_ray_hit(const World *w,
                       int node_idx,
                       Ray3 ray,
                       float max_t,
                       float *best_t,
                       Vec3 *best_n) {

    const WorldBvhNode *node;
    float               box_t;
    int                 hit;

    if (node_idx < 0 || node_idx >= w -> bvh_count) { return 0; }

    node = &w -> bvh_nodes[node_idx];

    if (!ray_intersect_aabb(ray, node -> bounds, *best_t, &box_t)) { return 0; }

    hit = 0;

    if (node -> count > 0) {

        int     i;

        for (i = 0; i < node -> count; ++i) {

            const WorldSurface *s = &w -> surfs[w -> bvh_indices[node -> first + i]];
            float               t;

            if (!s -> cast_shadow) { continue; }

            if (ray_intersect_tri(ray, s -> v[0], s -> v[1], s -> v[2], *best_t, &t)) {

                *best_t = t;
                if (best_n) { *best_n = s -> normal; }
                hit = 1;

            }

            if (!s -> is_tri &&
                ray_intersect_tri(ray, s -> v[0], s -> v[2], s -> v[3], *best_t, &t)) {

                *best_t = t;
                if (best_n) { *best_n = s -> normal; }
                hit = 1;

            }

        }

        return hit;

    }

    hit |= bvh_ray_hit(w, node -> left,  ray, max_t, best_t, best_n);
    hit |= bvh_ray_hit(w, node -> right, ray, max_t, best_t, best_n);

    return hit;

}

int world_raycast(const World *w,
                  Ray3 ray,
                  float max_t,
                  float *out_t,
                  Vec3 *out_normal) {

    float   best;
    int     hit;

    if (!w || w -> bvh_count <= 0) { return 0; }

    best = max_t;
    hit  = bvh_ray_hit(w, 0, ray, max_t, &best, out_normal);

    if (hit && out_t) { *out_t = best; }

    return hit;

}

static float compute_vertex_ao(const World *w, Vec3 pos, Vec3 n) {

    int     i;
    int     hits;
    Vec3    probe;

    hits  = 0;
    probe = v3_add(pos, v3_scale(n, 0.18f));

    for (i = 0; i < w -> col_count; ++i) {

        const WorldCollider *c = &w -> colliders[i];

        if (!c -> solid) { continue; }

        if (probe.x >= c -> bounds.min.x - 0.35f &&
            probe.x <= c -> bounds.max.x + 0.35f &&
            probe.y >= c -> bounds.min.y - 0.35f &&
            probe.y <= c -> bounds.max.y + 0.35f &&
            probe.z >= c -> bounds.min.z - 0.35f &&
            probe.z <= c -> bounds.max.z + 0.35f) {

            ++hits;

        }

    }

    if (hits <= 1) { return 1.0f; }
    if (hits == 2) { return 0.84f; }

    return 0.72f;

}

static Vec3 eval_surface_point(const WorldSurface *s, float lu, float lv) {

    if (s -> is_tri) {

        float   w0 = 1.0f - lu - lv;

        if (w0 < 0.0f) {

            lu = 1.0f - lu;
            lv = 1.0f - lv;
            w0 = 1.0f - lu - lv;

            if (w0 < 0.0f) { w0 = 0.0f; }

        }

        return v3_add(v3_scale(s -> v[0], w0),
                      v3_add(v3_scale(s -> v[1], lu),
                             v3_scale(s -> v[2], lv)));

    }

    {

        Vec3    top = v3_lerp(s -> v[0], s -> v[3], lu);
        Vec3    bot = v3_lerp(s -> v[1], s -> v[2], lu);

        return v3_lerp(top, bot, lv);

    }

}

void world_bake(World *w) {

    int     i;
    int     stat_count;
    int     lm_res;
    float   amb_r;
    float   amb_g;
    float   amb_b;
    float   sun_r;
    float   sun_g;
    float   sun_b;
    Vec3    sun_dir;

    if (!w || w -> surf_count <= 0) { return; }

    if (w -> bvh_nodes)   { free(w -> bvh_nodes);   w -> bvh_nodes   = NULL; }
    if (w -> bvh_indices) { free(w -> bvh_indices); w -> bvh_indices = NULL; }

    w -> bvh_nodes   = (WorldBvhNode *)malloc((size_t)(w -> surf_count * 2) * sizeof(WorldBvhNode));
    w -> bvh_indices = (int *)malloc((size_t)w -> surf_count * sizeof(int));
    w -> bvh_count   = 0;
    stat_count       = 0;

    if (w -> bvh_nodes && w -> bvh_indices) {

        for (i = 0; i < w -> surf_count; ++i) {

            if (!w -> surfs[i].is_dynamic) { w -> bvh_indices[stat_count++] = i; }

        }

        if (stat_count > 0) { build_bvh_recursive(w, 0, stat_count); }

    }

    w -> bounds = w -> surfs[0].bounds;

    for (i = 1; i < w -> surf_count; ++i) {

        w -> bounds = aabb_merge(w -> bounds, w -> surfs[i].bounds);

    }

    lm_res  = w -> cfg.lightmap_res;

    if (lm_res < 4)  { lm_res = 4; }
    if (lm_res > 16) { lm_res = 16; }

    amb_r   = (float)((w -> cfg.ambient_color >> 16) & 0xFFu) / 255.0f;
    amb_g   = (float)((w -> cfg.ambient_color >>  8) & 0xFFu) / 255.0f;
    amb_b   = (float)( w -> cfg.ambient_color        & 0xFFu) / 255.0f;
    sun_r   = (float)((w -> cfg.sun_color     >> 16) & 0xFFu) / 255.0f;
    sun_g   = (float)((w -> cfg.sun_color     >>  8) & 0xFFu) / 255.0f;
    sun_b   = (float)( w -> cfg.sun_color            & 0xFFu) / 255.0f;
    sun_dir = v3_norm(w -> cfg.sun_dir);

    for (i = 0; i < w -> surf_count; ++i) {

        WorldSurface   *s = &w -> surfs[i];
        int             nv = s -> is_tri ? 3 : 4;
        int             k;
        int             ly;
        int             lx;

        for (k = 0; k < nv; ++k) {

            s -> ao[k] = compute_vertex_ao(w, s -> v[k], s -> normal);

        }

        lm_free(&s -> lm);

        if (!lm_init(&s -> lm, lm_res, lm_res)) { continue; }

        {

            float   lm_r[1024];
            float   lm_g[1024];
            float   lm_b[1024];

            if (lm_res > 32) { lm_res = 32; }

            for (ly = 0; ly < lm_res; ++ly) {

                float   lv = (lm_res > 1) ? ((float)ly / (float)(lm_res - 1)) : 0.5f;

                for (lx = 0; lx < lm_res; ++lx) {

                    float   lu   = (lm_res > 1) ? ((float)lx / (float)(lm_res - 1)) : 0.5f;
                    Vec3    pt   = eval_surface_point(s, lu, lv);
                    Vec3    orig = v3_add(pt, v3_scale(s -> normal, 0.06f));
                    float   hemi = 0.72f + (0.28f * s -> normal.y);
                    float   lr   = amb_r * hemi;
                    float   lg   = amb_g * hemi;
                    float   lb   = amb_b * hemi;
                    float   sdot = v3_dot(s -> normal, sun_dir);
                    int     li;

                    if (sdot > 0.0f) {

                        Ray3    sray;
                        float   vis = 0.0f;
                        int     tp;

                        for (tp = 0; tp < 5; ++tp) {

                            float   ox = (tp == 1) ? 0.16f : (tp == 2) ? -0.16f : 0.0f;
                            float   oy = (tp == 3) ? 0.16f : (tp == 4) ? -0.16f : 0.0f;
                            Vec3    p_off = v3_add(orig,
                                                   v3_add(v3_scale(s -> tangent, ox),
                                                          v3_scale(s -> bitangent, oy)));

                            sray.origin = p_off;
                            sray.dir    = sun_dir;

                            if (!world_raycast(w, sray, 80.0f, NULL, NULL)) { vis += 0.20f; }

                        }

                        if (vis > 0.0f) {

                            float   s_scale = sdot * vis * (w -> cfg.has_skybox ? 0.82f : 0.35f);

                            lr += sun_r * s_scale;
                            lg += sun_g * s_scale;
                            lb += sun_b * s_scale;

                        }

                    }

                    for (li = 0; li < w -> light_count; ++li) {

                        const DynLight *dl = &w -> lights[li];
                        Vec3            to_l;
                        float           dist;
                        float           ndotl;

                        if (!dl -> active || dl -> style != 0) { continue; }

                        to_l = v3_sub(dl -> pos, orig);
                        dist = v3_len(to_l);

                        if (dist >= dl -> radius || dist < 0.02f) { continue; }

                        to_l  = v3_scale(to_l, 1.0f / dist);
                        ndotl = v3_dot(s -> normal, to_l);

                        if (ndotl <= 0.0f) { continue; }

                        {

                            Ray3    lray;

                            lray.origin = orig;
                            lray.dir    = to_l;

                            if (!world_raycast(w, lray, dist - 0.08f, NULL, NULL)) {

                                float   att = 1.0f - (dist / dl -> radius);

                                att = att * att * dl -> intensity * ndotl;
                                lr += dl -> r * att;
                                lg += dl -> g * att;
                                lb += dl -> b * att;

                            }

                        }

                    }

                    lm_r[(ly * lm_res) + lx] = lr;
                    lm_g[(ly * lm_res) + lx] = lg;
                    lm_b[(ly * lm_res) + lx] = lb;

                }

            }

            for (ly = 0; ly < lm_res; ++ly) {

                for (lx = 0; lx < lm_res; ++lx) {

                    float   sr   = 0.0f;
                    float   sg   = 0.0f;
                    float   sb   = 0.0f;
                    float   wsum = 0.0f;
                    int     dy;
                    int     dx;

                    for (dy = -1; dy <= 1; ++dy) {

                        int     sy = ly + dy;

                        if (sy < 0)       { sy = 0; }
                        if (sy >= lm_res) { sy = lm_res - 1; }

                        for (dx = -1; dx <= 1; ++dx) {

                            int     sx = lx + dx;
                            float   kw = (dx == 0 && dy == 0) ? 4.0f :
                                         (dx == 0 || dy == 0) ? 2.0f : 1.0f;
                            int     li;

                            if (sx < 0)       { sx = 0; }
                            if (sx >= lm_res) { sx = lm_res - 1; }

                            li    = (sy * lm_res) + sx;
                            sr   += lm_r[li] * kw;
                            sg   += lm_g[li] * kw;
                            sb   += lm_b[li] * kw;
                            wsum += kw;

                        }

                    }

                    sr /= wsum;
                    sg /= wsum;
                    sb /= wsum;

                    s -> lm.rgb[(ly * lm_res) + lx] = PACK_RGB(clamp_byte_w((int)(sr * 255.0f)),
                                                               clamp_byte_w((int)(sg * 255.0f)),
                                                               clamp_byte_w((int)(sb * 255.0f)));

                }

            }

        }

    }

    phys_clear_statics(&w -> phys);

    for (i = 0; i < w -> col_count; ++i) {

        const WorldCollider *c = &w -> colliders[i];

        phys_add_static(&w -> phys, (int)c -> type, c -> bounds, c -> ramp_dir, c -> solid);

    }

}

static int parse_legacy_grid(World *w, const PkgArchive *pkg, const u8 *data, u32 size) {

    u8      grid[64][64];
    int     gw;
    int     gh;
    u32     pos;
    int     gz;
    int     gx;
    int     t_wall[3];
    int     t_floor;
    int     t_ceil;
    float   cs;
    float   wh;
    int     have_spawn;

    memset(grid, 0, sizeof(grid));
    pos = 0;
    gz  = 0;
    gw  = 0;

    while (pos < size && gz < 64) {

        int     had_token = 0;

        gx = 0;

        while (pos < size && data[pos] != '\n' && data[pos] != '\r') {

            char    ch = (char)data[pos];

            if (!isspace((unsigned char)ch) && gx < 64) {

                if (ch == '1' || ch == '#')      { grid[gz][gx] = 1; }
                else if (ch == '2' || ch == '%') { grid[gz][gx] = 2; }
                else if (ch == '3' || ch == '@') { grid[gz][gx] = 3; }
                else if (ch == 'P' || ch == 'p') { grid[gz][gx] = 4; }
                else if (ch == 'C' || ch == 'c') { grid[gz][gx] = 5; }
                else if (ch == 'G' || ch == 'g') { grid[gz][gx] = 6; }

                ++gx;
                had_token = 1;

            }

            ++pos;

        }

        while (pos < size && (data[pos] == '\n' || data[pos] == '\r')) { ++pos; }

        if (had_token) {

            if (gx > gw) { gw = gx; }

            ++gz;

        }

    }

    gh = gz;

    if (gw < 3 || gh < 3) { return 0; }

    t_wall[0] = world_register_tex(w, pkg, "wall1", w -> cfg.wall_tex_1, SHADER_STANDARD, 0u);
    t_wall[1] = world_register_tex(w, pkg, "wall2", w -> cfg.wall_tex_2, SHADER_METAL_GLOSS, 0u);
    t_wall[2] = world_register_tex(w, pkg, "wall3", w -> cfg.wall_tex_3, SHADER_STANDARD, 0u);
    t_floor   = world_register_tex(w, pkg, "floor", w -> cfg.floor_tex,  SHADER_STANDARD, 0u);
    t_ceil    = world_register_tex(w, pkg, "ceil",  w -> cfg.ceil_tex,   SHADER_STANDARD, 0u);

    cs         = w -> cfg.cell_size;
    wh         = w -> cfg.wall_height;
    have_spawn = 0;

    world_add_box(w,
                  v3_make(0.0f, -0.4f, 0.0f),
                  v3_make((float)gw * cs, 0.0f, (float)gh * cs),
                  t_floor,
                  0.5f,
                  0.5f,
                  1);

    if (w -> cfg.has_ceiling) {

        world_add_box(w,
                      v3_make(0.0f, wh, 0.0f),
                      v3_make((float)gw * cs, wh + 0.4f, (float)gh * cs),
                      t_ceil,
                      0.5f,
                      0.5f,
                      1);

    }

    for (gz = 0; gz < gh; ++gz) {

        for (gx = 0; gx < gw; ++gx) {

            u8      cell = grid[gz][gx];
            float   x0   = (float)gx * cs;
            float   z0   = (float)gz * cs;

            if (cell >= 1 && cell <= 3) {

                world_add_box(w,
                              v3_make(x0, 0.0f, z0),
                              v3_make(x0 + cs, wh, z0 + cs),
                              t_wall[cell - 1],
                              0.5f,
                              0.5f,
                              1);

            } else if (cell == 4) {

                w -> spawn_x = x0 + (cs * 0.5f);
                w -> spawn_y = 0.0f;
                w -> spawn_z = z0 + (cs * 0.5f);
                have_spawn   = 1;

            } else if (cell == 5) {

                world_add_entity(w,
                                 ENT_CRYSTAL,
                                 v3_make(x0 + (cs * 0.5f), 0.0f, z0 + (cs * 0.5f)),
                                 0.32f,
                                 PACK_RGB(80, 230, 255));

            } else if (cell == 6) {

                world_add_entity(w,
                                 ENT_GOAL,
                                 v3_make(x0 + (cs * 0.5f), 0.0f, z0 + (cs * 0.5f)),
                                 0.48f,
                                 PACK_RGB(255, 200, 60));

            }

        }

    }

    if (!have_spawn) {

        w -> spawn_x = cs * 1.5f;
        w -> spawn_y = 0.0f;
        w -> spawn_z = cs * 1.5f;

    }

    world_add_light(w,
                    v3_make((float)gw * cs * 0.5f, wh - 0.5f, (float)gh * cs * 0.5f),
                    1.0f, 0.92f, 0.80f,
                    (float)gw * cs,
                    0.95f,
                    0);

    return 1;

}

static int parse_3d_map(World *w, const PkgArchive *pkg, const u8 *data, u32 size) {

    u32     pos;
    int     have_spawn;

    world_register_tex(w, pkg, "0",     w -> cfg.wall_tex_1, SHADER_STANDARD, 0u);
    world_register_tex(w, pkg, "1",     w -> cfg.wall_tex_2, SHADER_METAL_GLOSS, 0u);
    world_register_tex(w, pkg, "2",     w -> cfg.wall_tex_3, SHADER_STANDARD, 0u);
    world_register_tex(w, pkg, "floor", w -> cfg.floor_tex,  SHADER_STANDARD, 0u);
    world_register_tex(w, pkg, "ceil",  w -> cfg.ceil_tex,   SHADER_STANDARD, 0u);

    pos        = 0;
    have_spawn = 0;

    while (pos < size) {

        char    line[512];
        int     len;
        char    kw[32];

        len = 0;

        while (pos < size && data[pos] != '\n' && data[pos] != '\r') {

            if (len + 1 < (int)sizeof(line)) { line[len++] = (char)data[pos]; }

            ++pos;

        }

        while (pos < size && (data[pos] == '\n' || data[pos] == '\r')) { ++pos; }

        line[len] = '\0';

        if (sscanf(line, "%31s", kw) != 1) { continue; }

        if (kw[0] == '#' || kw[0] == ';') { continue; }

        if (strcmp(kw, "tex") == 0) {

            char    name[32];
            char    spec[64];
            char    sh_name[32];
            char    tint_s[16];
            int     n;

            sh_name[0] = '\0';
            tint_s[0]  = '\0';
            n          = sscanf(line, "%*s %31s %63s %31s %15s",
                                name, spec, sh_name, tint_s);

            if (n >= 2) {

                ShaderType  sh   = (n >= 3) ? parse_shader_name(sh_name) : SHADER_STANDARD;
                u32         tint = (n >= 4) ? parse_color_hex(tint_s, PACK_RGB(255, 255, 255))
                                            : PACK_RGB(255, 255, 255);

                world_register_tex(w, pkg, name, spec, sh, tint);

            }

        } else if (strcmp(kw, "sky") == 0) {

            char    top_s[16];
            char    hor_s[16];
            float   sx;
            float   sy;
            float   sz;
            int     n;

            n = sscanf(line, "%*s %15s %15s %f %f %f", top_s, hor_s, &sx, &sy, &sz);

            if (n >= 2) {

                w -> cfg.has_skybox  = 1;
                w -> cfg.sky_top     = parse_color_hex(top_s, w -> cfg.sky_top);
                w -> cfg.sky_horizon = parse_color_hex(hor_s, w -> cfg.sky_horizon);

                if (n == 5) { w -> cfg.sun_dir = v3_norm(v3_make(sx, sy, sz)); }

            }

        } else if (strcmp(kw, "fog") == 0) {

            char    fcol[16];
            float   fs;
            float   fe;

            if (sscanf(line, "%*s %15s %f %f", fcol, &fs, &fe) == 3) {

                w -> cfg.fog_color = parse_color_hex(fcol, w -> cfg.fog_color);
                w -> cfg.fog_start = fs;
                w -> cfg.fog_end   = fe;

            }

        } else if (strcmp(kw, "ambient") == 0) {

            char    acol[16];

            if (sscanf(line, "%*s %15s", acol) == 1) {

                w -> cfg.ambient_color = parse_color_hex(acol, w -> cfg.ambient_color);

            }

        } else if (strcmp(kw, "box") == 0) {

            float   x0;
            float   y0;
            float   z0;
            float   x1;
            float   y1;
            float   z1;
            char    tname[32];
            float   us;
            float   vs;
            int     n;

            us = 0.5f;
            vs = 0.5f;
            n  = sscanf(line, "%*s %f %f %f %f %f %f %31s %f %f",
                        &x0, &y0, &z0, &x1, &y1, &z1, tname, &us, &vs);

            if (n >= 7) {

                world_add_box(w,
                              v3_make(x0, y0, z0),
                              v3_make(x1, y1, z1),
                              world_find_tex(w, tname),
                              us,
                              vs,
                              1);

            }

        } else if (strcmp(kw, "ramp") == 0) {

            float   x0;
            float   y0;
            float   z0;
            float   x1;
            float   y1;
            float   z1;
            char    dir_s[16];
            char    tname[32];
            float   us;
            float   vs;
            int     n;

            us = 0.5f;
            vs = 0.5f;
            n  = sscanf(line, "%*s %f %f %f %f %f %f %15s %31s %f %f",
                        &x0, &y0, &z0, &x1, &y1, &z1, dir_s, tname, &us, &vs);

            if (n >= 8) {

                world_add_ramp(w,
                               v3_make(x0, y0, z0),
                               v3_make(x1, y1, z1),
                               parse_ramp_dir(dir_s),
                               world_find_tex(w, tname),
                               us,
                               vs);

            }

        } else if (strcmp(kw, "stairs") == 0) {

            float   x0;
            float   y0;
            float   z0;
            float   x1;
            float   y1;
            float   z1;
            int     steps;
            char    dir_s[16];
            char    tname[32];

            if (sscanf(line, "%*s %f %f %f %f %f %f %d %15s %31s",
                       &x0, &y0, &z0, &x1, &y1, &z1, &steps, dir_s, tname) == 9) {

                world_add_stairs(w,
                                 v3_make(x0, y0, z0),
                                 v3_make(x1, y1, z1),
                                 steps,
                                 parse_ramp_dir(dir_s),
                                 world_find_tex(w, tname));

            }

        } else if (strcmp(kw, "pillar") == 0) {

            float   cx;
            float   y0;
            float   cz;
            float   rad;
            float   ht;
            int     sides;
            char    tname[32];

            if (sscanf(line, "%*s %f %f %f %f %f %d %31s",
                       &cx, &y0, &cz, &rad, &ht, &sides, tname) == 7) {

                world_add_pillar(w,
                                 v3_make(cx, y0, cz),
                                 rad,
                                 ht,
                                 sides,
                                 world_find_tex(w, tname));

            }

        } else if (strcmp(kw, "quad") == 0) {

            float   ax, ay, az, bx, by, bz, cx, cy, cz, dx, dy, dz;
            char    tname[32];
            float   us;
            float   vs;
            int     n;

            us = 1.0f;
            vs = 1.0f;
            n  = sscanf(line, "%*s %f %f %f %f %f %f %f %f %f %f %f %f %31s %f %f",
                        &ax, &ay, &az, &bx, &by, &bz,
                        &cx, &cy, &cz, &dx, &dy, &dz,
                        tname, &us, &vs);

            if (n >= 13) {

                world_add_quad(w,
                               v3_make(ax, ay, az),
                               v3_make(bx, by, bz),
                               v3_make(cx, cy, cz),
                               v3_make(dx, dy, dz),
                               0.0f, 0.0f, us, vs,
                               world_find_tex(w, tname),
                               SHADER_STANDARD,
                               1);

            }

        } else if (strcmp(kw, "tri") == 0) {

            float   ax, ay, az, bx, by, bz, cx, cy, cz;
            char    tname[32];

            if (sscanf(line, "%*s %f %f %f %f %f %f %f %f %f %31s",
                       &ax, &ay, &az, &bx, &by, &bz, &cx, &cy, &cz, tname) == 10) {

                world_add_tri(w,
                              v3_make(ax, ay, az),
                              v3_make(bx, by, bz),
                              v3_make(cx, cy, cz),
                              0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f,
                              world_find_tex(w, tname),
                              SHADER_STANDARD,
                              1);

            }

        } else if (strcmp(kw, "light") == 0) {

            float   x, y, z, r, g, b, rad, inten;
            int     style;
            int     n;

            style = 0;
            inten = 1.0f;
            n     = sscanf(line, "%*s %f %f %f %f %f %f %f %f %d",
                           &x, &y, &z, &r, &g, &b, &rad, &inten, &style);

            if (n >= 7) {

                world_add_light(w, v3_make(x, y, z), r, g, b, rad, inten, style);

            }

        } else if (strcmp(kw, "spawn") == 0) {

            float   x;
            float   y;
            float   z;
            float   yaw;
            int     n;

            yaw = w -> cfg.spawn_yaw;
            n   = sscanf(line, "%*s %f %f %f %f", &x, &y, &z, &yaw);

            if (n >= 3) {

                w -> spawn_x   = x;
                w -> spawn_y   = y;
                w -> spawn_z   = z;
                w -> spawn_yaw = DEG2RAD(yaw);
                have_spawn     = 1;

            }

        } else if (strcmp(kw, "entity") == 0) {

            char    et[32];

            if (sscanf(line, "%*s %31s", et) == 1) {

                if (strcmp(et, "crystal") == 0) {

                    float   x, y, z;

                    if (sscanf(line, "%*s %*s %f %f %f", &x, &y, &z) == 3) {

                        world_add_entity(w,
                                         ENT_CRYSTAL,
                                         v3_make(x, y, z),
                                         0.32f,
                                         PACK_RGB(80, 230, 255));

                    }

                } else if (strcmp(et, "goal") == 0) {

                    float   x, y, z;

                    if (sscanf(line, "%*s %*s %f %f %f", &x, &y, &z) == 3) {

                        world_add_entity(w,
                                         ENT_GOAL,
                                         v3_make(x, y, z),
                                         0.48f,
                                         PACK_RGB(255, 200, 60));

                    }

                } else if (strcmp(et, "prop") == 0) {

                    float   x, y, z, rad;
                    char    col_s[16];
                    int     n;

                    rad = 0.4f;
                    col_s[0] = '\0';
                    n = sscanf(line, "%*s %*s %f %f %f %f %15s", &x, &y, &z, &rad, col_s);

                    if (n >= 3) {

                        world_add_entity(w,
                                         ENT_PROP,
                                         v3_make(x, y, z),
                                         rad,
                                         parse_color_hex(col_s, PACK_RGB(220, 120, 80)));

                    }

                } else if (strcmp(et, "mover") == 0) {

                    float   x0, y0, z0, x1, y1, z1, mx, my, mz, spd;
                    char    tname[32];

                    if (sscanf(line, "%*s %*s %f %f %f %f %f %f %f %f %f %f %31s",
                               &x0, &y0, &z0, &x1, &y1, &z1,
                               &mx, &my, &mz, &spd, tname) == 11) {

                        int     ss   = w -> surf_count;
                        int     cidx = world_add_box(w,
                                                     v3_make(x0, y0, z0),
                                                     v3_make(x1, y1, z1),
                                                     world_find_tex(w, tname),
                                                     0.5f,
                                                     0.5f,
                                                     1);
                        int     eidx = world_add_entity(w,
                                                        ENT_MOVER,
                                                        v3_make(x0, y0, z0),
                                                        0.0f,
                                                        0u);

                        if (eidx >= 0) {

                            WorldEntity *me = &w -> entities[eidx];

                            me -> size       = v3_make(x1 - x0, y1 - y0, z1 - z0);
                            me -> move_delta = v3_make(mx, my, mz);
                            me -> speed      = spd;
                            me -> col_idx    = cidx;
                            me -> surf_start = ss;
                            me -> surf_count = w -> surf_count - ss;

                            {

                                int     si;

                                for (si = ss; si < w -> surf_count; ++si) {

                                    w -> surfs[si].cast_shadow = 0;
                                    w -> surfs[si].is_dynamic  = 1;

                                }

                            }

                        }

                    }

                } else if (strcmp(et, "pickup") == 0) {

                    float   x, y, z, resp;
                    char    vname[24], col_s[16];
                    int     amt, n, idx;

                    resp     = 0.0f;
                    col_s[0] = '\0';
                    n        = sscanf(line, "%*s %*s %f %f %f %23s %d %f %15s",
                                      &x, &y, &z, vname, &amt, &resp, col_s);

                    if (n >= 5) {

                        u32     def_col = (str_icmp_w(vname, "health") == 0) ? PACK_RGB(80, 245, 110) :
                                          (str_icmp_w(vname, "ammo")   == 0) ? PACK_RGB(255, 175, 65) :
                                          (str_icmp_w(vname, "keys")   == 0) ? PACK_RGB(255, 230, 70) :
                                                                               PACK_RGB(95, 220, 255);

                        idx = world_add_entity(w,
                                               ENT_PICKUP,
                                               v3_make(x, y, z),
                                               0.34f,
                                               parse_color_hex(col_s, def_col));

                        if (idx >= 0) {

                            str_copy_w(w -> entities[idx].var_name,
                                       sizeof(w -> entities[idx].var_name),
                                       vname);
                            w -> entities[idx].amount       = amt;
                            w -> entities[idx].respawn_time = resp;

                        }

                    }

                } else if (strcmp(et, "jumppad") == 0) {

                    float   x, y, z, vx, vy, vz, rad;
                    int     n, idx;

                    rad = 0.75f;
                    n   = sscanf(line, "%*s %*s %f %f %f %f %f %f %f",
                                 &x, &y, &z, &vx, &vy, &vz, &rad);

                    if (n >= 6) {

                        idx = world_add_entity(w,
                                               ENT_JUMPPAD,
                                               v3_make(x, y, z),
                                               rad,
                                               PACK_RGB(45, 240, 255));

                        if (idx >= 0) {

                            w -> entities[idx].move_delta = v3_make(vx, vy, vz);

                        }

                    }

                } else if (strcmp(et, "teleporter") == 0) {

                    float   x, y, z, dx, dy, dz, rad;
                    int     n, idx;

                    rad = 0.75f;
                    n   = sscanf(line, "%*s %*s %f %f %f %f %f %f %f",
                                 &x, &y, &z, &dx, &dy, &dz, &rad);

                    if (n >= 6) {

                        idx = world_add_entity(w,
                                               ENT_TELEPORTER,
                                               v3_make(x, y, z),
                                               rad,
                                               PACK_RGB(215, 95, 255));

                        if (idx >= 0) {

                            w -> entities[idx].dest = v3_make(dx, dy, dz);

                        }

                    }

                } else if (strcmp(et, "hazard") == 0) {

                    float   x0, y0, z0, x1, y1, z1, cd;
                    int     dmg, n, idx;

                    cd = 0.50f;
                    n  = sscanf(line, "%*s %*s %f %f %f %f %f %f %d %f",
                                &x0, &y0, &z0, &x1, &y1, &z1, &dmg, &cd);

                    if (n >= 7) {

                        idx = world_add_entity(w,
                                               ENT_HAZARD,
                                               v3_make(x0, y0, z0),
                                               0.5f,
                                               PACK_RGB(255, 75, 45));

                        if (idx >= 0) {

                            w -> entities[idx].size     = v3_make(x1 - x0, y1 - y0, z1 - z0);
                            w -> entities[idx].amount   = dmg;
                            w -> entities[idx].cooldown = cd;

                        }

                    }

                } else if (strcmp(et, "button") == 0) {

                    float   x, y, z;
                    char    tgt[24], col_s[16];
                    int     n, idx;

                    col_s[0] = '\0';
                    n = sscanf(line, "%*s %*s %f %f %f %23s %15s",
                               &x, &y, &z, tgt, col_s);

                    if (n >= 4) {

                        idx = world_add_entity(w,
                                               ENT_BUTTON,
                                               v3_make(x, y, z),
                                               0.42f,
                                               parse_color_hex(col_s, PACK_RGB(255, 85, 75)));

                        if (idx >= 0) {

                            str_copy_w(w -> entities[idx].target,
                                       sizeof(w -> entities[idx].target),
                                       tgt);

                        }

                    }

                } else if (strcmp(et, "door") == 0) {

                    char    did[24], tname[32], req[24];
                    float   x0, y0, z0, x1, y1, z1, mx, my, mz, spd;
                    int     n;

                    req[0] = '\0';
                    n      = sscanf(line,
                                    "%*s %*s %23s %f %f %f %f %f %f %f %f %f %f %31s %23s",
                                    did, &x0, &y0, &z0, &x1, &y1, &z1,
                                    &mx, &my, &mz, &spd, tname, req);

                    if (n >= 12) {

                        int     ss   = w -> surf_count;
                        int     cidx = world_add_box(w,
                                                     v3_make(x0, y0, z0),
                                                     v3_make(x1, y1, z1),
                                                     world_find_tex(w, tname),
                                                     0.5f,
                                                     0.5f,
                                                     1);
                        int     eidx = world_add_entity(w,
                                                        ENT_DOOR,
                                                        v3_make(x0, y0, z0),
                                                        0.0f,
                                                        0u);

                        if (eidx >= 0) {

                            WorldEntity *de = &w -> entities[eidx];
                            int          si;

                            str_copy_w(de -> id,       sizeof(de -> id),       did);
                            str_copy_w(de -> var_name, sizeof(de -> var_name), req);

                            de -> size       = v3_make(x1 - x0, y1 - y0, z1 - z0);
                            de -> move_delta = v3_make(mx, my, mz);
                            de -> speed      = spd;
                            de -> col_idx    = cidx;
                            de -> surf_start = ss;
                            de -> surf_count = w -> surf_count - ss;

                            for (si = ss; si < w -> surf_count; ++si) {

                                w -> surfs[si].cast_shadow = 0;
                                w -> surfs[si].is_dynamic  = 1;

                            }

                        }

                    }

                } else if (strcmp(et, "trigger") == 0) {

                    float   x0, y0, z0, x1, y1, z1;
                    char    tgt[24];
                    int     once, n, idx;

                    once = 1;
                    n    = sscanf(line, "%*s %*s %f %f %f %f %f %f %23s %d",
                                  &x0, &y0, &z0, &x1, &y1, &z1, tgt, &once);

                    if (n >= 7) {

                        idx = world_add_entity(w,
                                               ENT_TRIGGER,
                                               v3_make(x0, y0, z0),
                                               0.5f,
                                               0u);

                        if (idx >= 0) {

                            w -> entities[idx].size = v3_make(x1 - x0, y1 - y0, z1 - z0);
                            w -> entities[idx].once = once;
                            str_copy_w(w -> entities[idx].target,
                                       sizeof(w -> entities[idx].target),
                                       tgt);

                        }

                    }

                } else if (strcmp(et, "npc") == 0) {

                    float   x, y, z, px, py, pz, spd;
                    int     hp, n, idx;
                    char    tgt[24];

                    tgt[0] = '\0';
                    n      = sscanf(line, "%*s %*s %f %f %f %f %f %f %d %f %23s",
                                    &x, &y, &z, &px, &py, &pz, &hp, &spd, tgt);

                    if (n >= 8) {

                        idx = world_add_entity(w,
                                               ENT_NPC,
                                               v3_make(x, y, z),
                                               0.48f,
                                               PACK_RGB(235, 70, 75));

                        if (idx >= 0) {

                            WorldEntity *ne = &w -> entities[idx];

                            ne -> move_delta = v3_make(px, py, pz);
                            ne -> hp         = hp;
                            ne -> max_hp     = hp;
                            ne -> speed      = spd;
                            str_copy_w(ne -> target, sizeof(ne -> target), tgt);

                        }

                    }

                } else if (strcmp(et, "spawner") == 0) {

                    char    sid[24], kind[24], tname[32];
                    float   x, y, z;
                    int     n, idx;

                    tname[0] = '\0';
                    n        = sscanf(line, "%*s %*s %23s %f %f %f %23s %31s",
                                      sid, &x, &y, &z, kind, tname);

                    if (n >= 5) {

                        idx = world_add_entity(w,
                                               ENT_SPAWNER,
                                               v3_make(x, y, z),
                                               0.35f,
                                               PACK_RGB(160, 220, 255));

                        if (idx >= 0) {

                            str_copy_w(w -> entities[idx].id,       sizeof(w -> entities[idx].id),       sid);
                            str_copy_w(w -> entities[idx].var_name, sizeof(w -> entities[idx].var_name), kind);
                            w -> entities[idx].tex_id = tname[0] ? world_find_tex(w, tname) : 0;

                        }

                    }

                }

            }

        } else if (strcmp(kw, "var") == 0 || strcmp(kw, "tvar") == 0) {

            char    vname[24];
            int     vval;

            if (sscanf(line, "%*s %23s %d", vname, &vval) == 2) {

                int     vi;

                world_set_var(w, vname, vval);

                if (strcmp(kw, "tvar") == 0) { world_track_var(w, vname, 1); }

                for (vi = 0; vi < w -> var_count; ++vi) {

                    if (str_icmp_w(w -> vars[vi].name, vname) == 0) {

                        w -> vars[vi].initial_value = vval;
                        break;

                    }

                }

            }

        } else if (strcmp(kw, "rule") == 0) {

            char    vname[24], ops[8], act[16], arg1[32];
            int     cmp_val, arg2, n;

            arg2 = 0;
            n    = sscanf(line, "%*s %23s %7s %d %15s %31s %d",
                          vname, ops, &cmp_val, act, arg1, &arg2);

            if (n >= 5 && w -> rule_count < WORLD_MAX_RULES) {

                WorldRule  *rl = &w -> rules[w -> rule_count++];

                memset(rl, 0, sizeof(*rl));
                rl -> active  = 1;
                rl -> once    = 1;
                rl -> cmp_val = cmp_val;
                rl -> arg2    = arg2;
                str_copy_w(rl -> var_name, sizeof(rl -> var_name), vname);
                str_copy_w(rl -> arg1,     sizeof(rl -> arg1),     arg1);

                if (strcmp(ops, "==") == 0)      { rl -> op = RULE_OP_EQ; }
                else if (strcmp(ops, "!=") == 0) { rl -> op = RULE_OP_NE; }
                else if (strcmp(ops, ">=") == 0) { rl -> op = RULE_OP_GE; }
                else if (strcmp(ops, "<=") == 0) { rl -> op = RULE_OP_LE; }
                else if (strcmp(ops, ">") == 0)  { rl -> op = RULE_OP_GT; }
                else                             { rl -> op = RULE_OP_LT; }

                if (strcmp(act, "fire") == 0)       { rl -> action = RULE_ACT_FIRE; }
                else if (strcmp(act, "set") == 0)   { rl -> action = RULE_ACT_SET; }
                else if (strcmp(act, "add") == 0)   { rl -> action = RULE_ACT_ADD; }
                else if (strcmp(act, "phase") == 0) { rl -> action = RULE_ACT_PHASE; }
                else                                { rl -> action = RULE_ACT_MSG; }

            }

        } else if (strcmp(kw, "phys_box") == 0) {

            float   x, y, z, hx, hy, hz, mass;
            char    tname[32], col_s[16];
            int     n;

            col_s[0] = '\0';
            n = sscanf(line, "%*s %f %f %f %f %f %f %f %31s %15s",
                       &x, &y, &z, &hx, &hy, &hz, &mass, tname, col_s);

            if (n >= 8) {

                phys_add_box(&w -> phys,
                             v3_make(x, y, z),
                             v3_make(hx, hy, hz),
                             mass,
                             world_find_tex(w, tname),
                             parse_color_hex(col_s, PACK_RGB(220, 200, 175)));

            }

        } else if (strcmp(kw, "phys_sphere") == 0) {

            float   x, y, z, rad, mass;
            char    tname[32], col_s[16];
            int     n;

            col_s[0] = '\0';
            n = sscanf(line, "%*s %f %f %f %f %f %31s %15s",
                       &x, &y, &z, &rad, &mass, tname, col_s);

            if (n >= 6) {

                phys_add_sphere(&w -> phys,
                                v3_make(x, y, z),
                                rad,
                                mass,
                                world_find_tex(w, tname),
                                parse_color_hex(col_s, PACK_RGB(185, 225, 255)));

            }

        } else if (strcmp(kw, "joint") == 0) {

            int     ba, bb;
            float   rlen, stiff;

            stiff = 0.85f;

            if (sscanf(line, "%*s %d %d %f %f", &ba, &bb, &rlen, &stiff) >= 3) {

                Vec3    anchor_b = v3_make(0.0f, 0.0f, 0.0f);

                if (bb < 0 && ba >= 0 && ba < w -> phys.body_count) {

                    anchor_b = v3_add(w -> phys.bodies[ba].pos, v3_make(0.0f, rlen, 0.0f));

                }

                phys_add_joint(&w -> phys,
                               ba,
                               bb,
                               v3_make(0.0f, 0.0f, 0.0f),
                               anchor_b,
                               rlen,
                               stiff,
                               0.25f);

            }

        }

    }

    if (!have_spawn) {

        w -> spawn_x   = 2.5f;
        w -> spawn_y   = 0.0f;
        w -> spawn_z   = 2.5f;
        w -> spawn_yaw = DEG2RAD(w -> cfg.spawn_yaw);

    }

    return w -> surf_count > 0;

}

void world_init(World *w) {

    if (!w) { return; }

    memset(w, 0, sizeof(*w));

    phys_init(&w -> phys);
    w -> phase = PHASE_PLAYING;

    world_set_var(w, "health", 100);
    world_set_var(w, "score",  0);
    world_set_var(w, "ammo",   32);
    world_set_var(w, "keys",   0);

}

void world_free(World *w) {

    int     i;

    if (!w) { return; }

    for (i = 0; i < w -> tex_count; ++i) { tex_free(&w -> textures[i].tex); }

    w -> tex_count = 0;

    if (w -> surfs) {

        for (i = 0; i < w -> surf_count; ++i) { lm_free(&w -> surfs[i].lm); }

        free(w -> surfs);
        w -> surfs = NULL;

    }

    w -> surf_count = 0;
    w -> surf_cap   = 0;

    if (w -> colliders) {

        free(w -> colliders);
        w -> colliders = NULL;

    }

    w -> col_count = 0;
    w -> col_cap   = 0;

    if (w -> bvh_nodes) {

        free(w -> bvh_nodes);
        w -> bvh_nodes = NULL;

    }

    if (w -> bvh_indices) {

        free(w -> bvh_indices);
        w -> bvh_indices = NULL;

    }

    w -> bvh_count    = 0;
    w -> light_count  = 0;
    w -> entity_count = 0;
    w -> loaded       = 0;

}

int world_load_from_pkg(World *w,
                        const PkgArchive *pkg,
                        char *err_buf,
                        int err_len) {

    const PkgEntry *cfg_ent;
    const PkgEntry *map_ent;
    u32             pos;
    int             is_3d;
    int             ok;

    if (!w || !pkg) {

        str_copy_w(err_buf, err_len, "Invalid package or world pointer");

        return 0;

    }

    world_free(w);
    world_init(w);

    cfg_ent = pkg_find(pkg, "game.cfg");

    if (cfg_ent) {

        pkg_cfg_parse(&w -> cfg, cfg_ent -> data, cfg_ent -> size);

    } else {

        pkg_cfg_defaults(&w -> cfg);

    }

    map_ent = pkg_find(pkg, w -> cfg.map_entry);

    if (!map_ent || !map_ent -> data || map_ent -> size == 0) {

        str_copy_w(err_buf, err_len, "Missing map entry in package");

        return 0;

    }

    pos   = 0;
    is_3d = 0;

    while (pos < map_ent -> size &&
           (isspace((unsigned char)map_ent -> data[pos]) ||
            map_ent -> data[pos] == '#')) {

        if (map_ent -> data[pos] == '#') {

            while (pos < map_ent -> size && map_ent -> data[pos] != '\n') { ++pos; }

        } else {

            ++pos;

        }

    }

    if (pos < map_ent -> size &&
        isalpha((unsigned char)map_ent -> data[pos]) &&
        map_ent -> data[pos] != 'P' &&
        map_ent -> data[pos] != 'C' &&
        map_ent -> data[pos] != 'G') {

        is_3d = 1;

    }

    ok = is_3d
         ? parse_3d_map(w, pkg, map_ent -> data, map_ent -> size)
         : parse_legacy_grid(w, pkg, map_ent -> data, map_ent -> size);

    if (!ok || w -> surf_count <= 0) {

        world_free(w);
        str_copy_w(err_buf, err_len, "Invalid or empty 3D world map");

        return 0;

    }

    world_bake(w);
    w -> loaded = 1;

    return 1;

}

static void shift_box_surfaces(World *w, WorldEntity *me, Vec3 delta) {

    int     i;
    int     k;

    if (me -> col_idx >= 0 && me -> col_idx < w -> col_count) {

        WorldCollider  *col = &w -> colliders[me -> col_idx];

        col -> bounds.min = v3_add(col -> bounds.min, delta);
        col -> bounds.max = v3_add(col -> bounds.max, delta);

        phys_update_static(&w -> phys, me -> col_idx, col -> bounds, col -> solid);

    }

    if (me -> surf_start >= 0) {

        for (i = 0; i < me -> surf_count; ++i) {

            WorldSurface   *s = &w -> surfs[me -> surf_start + i];

            for (k = 0; k < 4; ++k) { s -> v[k] = v3_add(s -> v[k], delta); }

            s -> bounds.min = v3_add(s -> bounds.min, delta);
            s -> bounds.max = v3_add(s -> bounds.max, delta);
            s -> center     = v3_add(s -> center, delta);

        }

    }

}

void world_reset_entities(World *w) {

    int     i;

    if (!w) { return; }

    w -> phase           = PHASE_PLAYING;
    w -> items_collected = 0;
    w -> goal_reached    = 0;
    w -> event_msg[0]    = '\0';

    for (i = 0; i < w -> var_count; ++i) {

        w -> vars[i].value = w -> vars[i].initial_value;

    }

    for (i = 0; i < w -> rule_count; ++i) {

        w -> rules[i].triggered = 0;

    }

    for (i = 0; i < w -> entity_count; ++i) {

        WorldEntity    *e = &w -> entities[i];

        if (e -> type == ENT_PROJECTILE) {

            e -> active = 0;
            continue;

        }

        if (e -> type == ENT_DOOR && e -> state != 0) {

            Vec3    back = v3_sub(e -> base_pos, e -> pos);

            e -> pos   = e -> base_pos;
            e -> state = 0;
            shift_box_surfaces(w, e, back);

        } else if (e -> type == ENT_MOVER) {

            Vec3    back = v3_sub(e -> base_pos, e -> pos);

            e -> pos = e -> base_pos;
            shift_box_surfaces(w, e, back);

        }

        if (e -> type == ENT_NPC) {

            e -> pos   = e -> base_pos;
            e -> hp    = e -> max_hp;
            e -> state = 0;
            e -> timer = 0.0f;

        }

        if (e -> type == ENT_BUTTON) {

            e -> state = 0;
            e -> color = PACK_RGB(255, 85, 75);

        }

        e -> active = 1;
        e -> timer  = 0.0f;

        if (e -> light_idx >= 0 &&
            e -> light_idx < w -> light_count) {

            w -> lights[e -> light_idx].active = 1;

        }

    }

}

static GameVar *find_var(World *w, const char *name) {

    int     i;

    if (!w || !name || !name[0]) { return NULL; }

    for (i = 0; i < w -> var_count; ++i) {

        if (str_icmp_w(w -> vars[i].name, name) == 0) { return &w -> vars[i]; }

    }

    return NULL;

}

void world_set_var(World *w, const char *name, int value) {

    GameVar    *v;

    if (!w || !name || !name[0]) { return; }

    v = find_var(w, name);

    if (v) {

        v -> value = value;
        return;

    }

    if (w -> var_count >= WORLD_MAX_VARS) { return; }

    v = &w -> vars[w -> var_count++];
    memset(v, 0, sizeof(*v));
    str_copy_w(v -> name, sizeof(v -> name), name);
    v -> value         = value;
    v -> initial_value = value;

}

void world_add_var(World *w, const char *name, int delta) {

    GameVar    *v;

    if (!w || !name || !name[0]) { return; }

    v = find_var(w, name);

    if (!v) {

        world_set_var(w, name, delta);

        return;

    }

    v -> value += delta;

}

int world_get_var(const World *w, const char *name, int default_val) {

    int     i;

    if (!w || !name || !name[0]) { return default_val; }

    for (i = 0; i < w -> var_count; ++i) {

        if (str_icmp_w(w -> vars[i].name, name) == 0) { return w -> vars[i].value; }

    }

    return default_val;

}

void world_track_var(World *w, const char *name, int tracked) {

    GameVar    *v = find_var(w, name);

    if (!v && tracked) {

        world_set_var(w, name, 0);
        v = find_var(w, name);

    }

    if (v) { v -> tracked = tracked ? 1 : 0; }

}

static int spawn_projectile(World *w,
                            Vec3 pos,
                            Vec3 vel,
                            int owner,
                            int dmg,
                            u32 color) {

    int             idx = -1;
    int             i;
    WorldEntity    *e;

    for (i = 0; i < w -> entity_count; ++i) {

        if (w -> entities[i].type == ENT_PROJECTILE && !w -> entities[i].active) {

            idx = i;
            break;

        }

    }

    if (idx < 0) {

        idx = world_add_entity(w, ENT_PROJECTILE, pos, 0.16f, color);

    }

    if (idx < 0) { return -1; }

    e              = &w -> entities[idx];
    e -> type      = ENT_PROJECTILE;
    e -> pos       = pos;
    e -> base_pos  = pos;
    e -> vel       = vel;
    e -> radius    = 0.16f;
    e -> color     = color;
    e -> active    = 1;
    e -> amount    = dmg;
    e -> owner     = owner;
    e -> timer     = 2.6f;

    return idx;

}

void world_fire_event(World *w, Player *p, const char *target_id) {

    int     i;

    if (!w || !target_id || !target_id[0]) { return; }

    for (i = 0; i < w -> entity_count; ++i) {

        WorldEntity    *e = &w -> entities[i];

        if (!e -> id[0] || str_icmp_w(e -> id, target_id) != 0) { continue; }

        if (e -> type == ENT_DOOR) {

            e -> state = e -> state ? 0 : 1;

        } else if (e -> type == ENT_SPAWNER) {

            if (str_icmp_w(e -> var_name, "sphere") == 0) {

                phys_add_sphere(&w -> phys,
                                e -> pos,
                                0.42f,
                                6.0f,
                                e -> tex_id,
                                PACK_RGB(185, 225, 255));

            } else if (str_icmp_w(e -> var_name, "npc") == 0) {

                int     ni = world_add_entity(w,
                                              ENT_NPC,
                                              e -> pos,
                                              0.48f,
                                              PACK_RGB(235, 70, 75));

                if (ni >= 0) {

                    w -> entities[ni].hp     = 40;
                    w -> entities[ni].max_hp = 40;
                    w -> entities[ni].speed  = 2.6f;

                }

            } else {

                phys_add_box(&w -> phys,
                             e -> pos,
                             v3_make(0.38f, 0.38f, 0.38f),
                             8.0f,
                             e -> tex_id,
                             PACK_RGB(230, 195, 145));

            }

        } else if (e -> type == ENT_GOAL) {

            e -> active = 1;

        } else if (e -> type == ENT_TRIGGER ||
                   e -> type == ENT_HAZARD ||
                   e -> type == ENT_TELEPORTER) {

            e -> active = !e -> active;

        }

    }

    if (p && p -> noclip) { return; }

}

static void eval_rules(World *w, Player *p) {

    int     i;

    for (i = 0; i < w -> rule_count; ++i) {

        WorldRule  *rl = &w -> rules[i];
        int         val;
        int         pass = 0;

        if (!rl -> active || (rl -> once && rl -> triggered)) { continue; }

        val = world_get_var(w, rl -> var_name, 0);

        switch (rl -> op) {

            case RULE_OP_EQ: pass = (val == rl -> cmp_val); break;
            case RULE_OP_NE: pass = (val != rl -> cmp_val); break;
            case RULE_OP_GE: pass = (val >= rl -> cmp_val); break;
            case RULE_OP_LE: pass = (val <= rl -> cmp_val); break;
            case RULE_OP_GT: pass = (val >  rl -> cmp_val); break;
            case RULE_OP_LT: pass = (val <  rl -> cmp_val); break;

        }

        if (!pass) { continue; }

        rl -> triggered = 1;

        if (rl -> action == RULE_ACT_FIRE) {

            world_fire_event(w, p, rl -> arg1);

        } else if (rl -> action == RULE_ACT_SET) {

            world_set_var(w, rl -> arg1, rl -> arg2);

        } else if (rl -> action == RULE_ACT_ADD) {

            world_add_var(w, rl -> arg1, rl -> arg2);

        } else if (rl -> action == RULE_ACT_PHASE) {

            if (str_icmp_w(rl -> arg1, "victory") == 0) {

                w -> phase        = PHASE_VICTORY;
                w -> goal_reached = 1;

            } else if (str_icmp_w(rl -> arg1, "gameover") == 0) {

                w -> phase = PHASE_GAMEOVER;

            } else {

                w -> phase = PHASE_PLAYING;

            }

        } else if (rl -> action == RULE_ACT_MSG) {

            str_copy_w(w -> event_msg, sizeof(w -> event_msg), rl -> arg1);

        }

    }

}

void world_update(World *w, float time_sec, float dt) {

    int     i;

    if (!w || !w -> loaded) { return; }

    for (i = 0; i < w -> light_count; ++i) {

        DynLight   *dl   = &w -> lights[i];
        float       base = w -> light_base_int[i];

        if (!dl -> active) { continue; }

        if (dl -> style == 1) {

            float   f = 0.85f +
                        (0.10f * (float)sin((double)(time_sec * 11.0f + (float)i))) +
                        (0.08f * (float)cos((double)(time_sec * 23.0f + (float)i * 2.0f)));

            dl -> intensity = base * f;

        } else if (dl -> style == 2) {

            float   p = 0.78f + (0.22f * (float)sin((double)(time_sec * 3.0f + (float)i)));

            dl -> intensity = base * p;

        } else if (dl -> style == 3) {

            float   st = (float)sin((double)(time_sec * 8.0f + (float)i));

            dl -> intensity = (st > 0.0f) ? base : (base * 0.15f);

        }

    }

    for (i = 0; i < w -> entity_count; ++i) {

        WorldEntity    *e = &w -> entities[i];

        if (e -> type == ENT_MOVER) {

            float   t      = 0.5f - (0.5f * (float)cos((double)(time_sec * e -> speed)));
            Vec3    target = v3_add(e -> base_pos, v3_scale(e -> move_delta, t));
            Vec3    delta  = v3_sub(target, e -> pos);

            e -> pos = target;
            shift_box_surfaces(w, e, delta);

        } else if (e -> type == ENT_DOOR) {

            Vec3    target = e -> state
                             ? v3_add(e -> base_pos, e -> move_delta)
                             : e -> base_pos;
            Vec3    diff   = v3_sub(target, e -> pos);
            float   dlen   = v3_len(diff);

            if (dlen > 0.002f) {

                float   step = e -> speed * dt;
                Vec3    delta;

                if (step > dlen) { step = dlen; }

                delta    = v3_scale(diff, step / dlen);
                e -> pos = v3_add(e -> pos, delta);
                shift_box_surfaces(w, e, delta);

            }

        }

    }

}

static int point_in_entity_box(Vec3 pt, const WorldEntity *e, float expand_xz, float expand_y) {

    float   x0 = e -> pos.x - expand_xz;
    float   x1 = e -> pos.x + e -> size.x + expand_xz;
    float   y0 = e -> pos.y - 0.1f;
    float   y1 = e -> pos.y + e -> size.y + expand_y;
    float   z0 = e -> pos.z - expand_xz;
    float   z1 = e -> pos.z + e -> size.z + expand_xz;

    return (pt.x >= x0 && pt.x <= x1 &&
            pt.y >= y0 && pt.y <= y1 &&
            pt.z >= z0 && pt.z <= z1);

}

int world_step_gameplay(World *w,
                        Player *p,
                        const InputState *in,
                        float dt,
                        char *out_msg,
                        int msg_len) {

    int     sfx = WORLD_SFX_NONE;
    int     i;
    Vec3    eye;
    Vec3    look;

    if (!w || !p || !w -> loaded) { return WORLD_SFX_NONE; }

    if (out_msg && msg_len > 0) { out_msg[0] = '\0'; }

    if (p -> shoot_cooldown > 0.0f) {

        p -> shoot_cooldown -= dt;

        if (p -> shoot_cooldown < 0.0f) { p -> shoot_cooldown = 0.0f; }

    }

    if (p -> hurt_timer > 0.0f) {

        p -> hurt_timer -= dt;

        if (p -> hurt_timer < 0.0f) { p -> hurt_timer = 0.0f; }

    }

    eye = player_eye_pos(p);
    {

        float   cp = (float)cos((double)p -> pitch);
        float   sp = (float)sin((double)p -> pitch);
        float   sy = (float)sin((double)p -> yaw);
        float   cy = (float)cos((double)p -> yaw);

        look = v3_norm(v3_make(sy * cp, sp, cy * cp));

    }

    if (in && in -> mouse_grabbed && w -> phase == PHASE_PLAYING) {

        if ((in -> mouse_clicked & MOUSE_BTN_RIGHT) || in -> pressed[KEY_G]) {

            if (p -> held_body >= 0 && p -> held_body < w -> phys.body_count) {

                PhysBody   *hb = &w -> phys.bodies[p -> held_body];

                hb -> grabbed = 0;
                phys_wake(hb);
                hb -> vel     = v3_add(p -> vel, v3_scale(look, 14.0f));
                p -> held_body = -1;
                sfx           = WORLD_SFX_GRAB;

            } else {

                int     hit_b = -1;
                float   hit_t = 0.0f;
                Ray3    g_ray;

                g_ray.origin = eye;
                g_ray.dir    = look;

                if (phys_raycast(&w -> phys,
                                 g_ray,
                                 6.0f,
                                 &hit_b,
                                 &hit_t,
                                 NULL) &&
                    hit_b >= 0 &&
                    w -> phys.bodies[hit_b].inv_mass > 0.0f) {

                    w -> phys.bodies[hit_b].grabbed = 1;
                    phys_wake(&w -> phys.bodies[hit_b]);
                    p -> held_body = hit_b;
                    p -> held_dist = (hit_t < 1.6f) ? 1.6f : ((hit_t > 3.4f) ? 3.4f : hit_t);
                    sfx            = WORLD_SFX_GRAB;

                    if (out_msg) { str_copy_w(out_msg, msg_len, "GRAVITY HOLD"); }

                }

            }

        }

        if ((in -> mouse_clicked & MOUSE_BTN_LEFT) && p -> shoot_cooldown <= 0.0f) {

            if (p -> held_body >= 0 && p -> held_body < w -> phys.body_count) {

                PhysBody   *hb = &w -> phys.bodies[p -> held_body];

                hb -> grabbed = 0;
                phys_wake(hb);
                hb -> vel     = v3_add(p -> vel, v3_scale(look, 20.0f));
                p -> held_body = -1;
                p -> shoot_cooldown = 0.22f;
                sfx = WORLD_SFX_SHOOT;

                if (out_msg) { str_copy_w(out_msg, msg_len, "LAUNCHED!"); }

            } else {

                int     ammo = world_get_var(w, "ammo", 0);

                p -> shoot_cooldown = 0.24f;

                if (ammo > 0) {

                    world_add_var(w, "ammo", -1);
                    spawn_projectile(w,
                                     v3_add(eye, v3_scale(look, 0.5f)),
                                     v3_add(p -> vel, v3_scale(look, 24.0f)),
                                     1,
                                     25,
                                     PACK_RGB(90, 235, 255));
                    sfx = WORLD_SFX_SHOOT;

                } else {

                    int     hit_b = -1;
                    float   hit_t = 0.0f;
                    Ray3    m_ray;

                    m_ray.origin = eye;
                    m_ray.dir    = look;

                    if (phys_raycast(&w -> phys,
                                     m_ray,
                                     3.4f,
                                     &hit_b,
                                     &hit_t,
                                     NULL) && hit_b >= 0) {

                        Vec3    hp = v3_add(eye, v3_scale(look, hit_t));

                        phys_apply_impulse_at(&w -> phys.bodies[hit_b],
                                              v3_scale(look, 14.0f),
                                              hp);
                        sfx = WORLD_SFX_GRAB;

                    }

                }

            }

        }

        if (in -> pressed[KEY_E]) {

            float   best_d2 = 9.0f;
            int     best_e  = -1;

            for (i = 0; i < w -> entity_count; ++i) {

                WorldEntity    *e = &w -> entities[i];

                if (!e -> active) { continue; }

                if (e -> type == ENT_BUTTON) {

                    Vec3    rel = v3_sub(v3_add(e -> pos, v3_make(0.0f, 0.9f, 0.0f)), eye);
                    float   d2  = v3_len_sq(rel);

                    if (d2 < best_d2) {

                        best_d2 = d2;
                        best_e  = i;

                    }

                } else if (e -> type == ENT_DOOR) {

                    Vec3    c   = v3_add(e -> pos, v3_scale(e -> size, 0.5f));
                    Vec3    rel = v3_sub(c, eye);
                    float   d2  = v3_len_sq(rel);

                    if (d2 < 10.5f && d2 < best_d2) {

                        best_d2 = d2;
                        best_e  = i;

                    }

                }

            }

            if (best_e >= 0) {

                WorldEntity    *be = &w -> entities[best_e];

                if (be -> type == ENT_BUTTON) {

                    be -> state = !be -> state;
                    be -> color = be -> state ? PACK_RGB(70, 255, 130) : PACK_RGB(255, 85, 75);
                    world_fire_event(w, p, be -> target);
                    sfx = WORLD_SFX_SWITCH;

                    if (out_msg) { str_copy_w(out_msg, msg_len, "SWITCH ACTIVATED"); }

                } else if (be -> type == ENT_DOOR) {

                    if (be -> var_name[0] &&
                        world_get_var(w, be -> var_name, 0) <= 0) {

                        if (out_msg) { str_copy_w(out_msg, msg_len, "LOCKED - NEED KEY!"); }

                    } else {

                        be -> state = !be -> state;
                        sfx = WORLD_SFX_SWITCH;

                        if (out_msg) { str_copy_w(out_msg, msg_len, be -> state ? "DOOR OPEN" : "DOOR CLOSED"); }

                    }

                }

            }

        }

    }

    if (p -> held_body >= 0 && p -> held_body < w -> phys.body_count) {

        PhysBody   *hb = &w -> phys.bodies[p -> held_body];

        if (!hb -> active || w -> phase != PHASE_PLAYING) {

            hb -> grabbed  = 0;
            p -> held_body = -1;

        } else {

            Vec3    target;
            Vec3    diff;

            if (in) {

                p -> held_dist += (float)in -> mouse_wheel * 0.25f;

                if (p -> held_dist < 1.3f) { p -> held_dist = 1.3f; }
                if (p -> held_dist > 4.6f) { p -> held_dist = 4.6f; }

            }

            target        = v3_add(eye, v3_scale(look, p -> held_dist));
            diff          = v3_sub(target, hb -> pos);
            hb -> vel     = v3_clamp_len(v3_scale(diff, 14.0f), 16.0f);
            hb -> ang_vel = v3_scale(hb -> ang_vel, 0.85f);
            phys_wake(hb);

        }

    }

    phys_step(&w -> phys, dt);

    for (i = 0; i < w -> entity_count; ++i) {

        WorldEntity    *e = &w -> entities[i];

        if (e -> timer > 0.0f) {

            e -> timer -= dt;

            if (e -> timer < 0.0f) {

                e -> timer = 0.0f;

                if (!e -> active && e -> type == ENT_PICKUP && e -> respawn_time > 0.0f) {

                    e -> active = 1;

                }

            }

        }

        if (!e -> active) { continue; }

        if (e -> type == ENT_CRYSTAL || e -> type == ENT_PICKUP || e -> type == ENT_GOAL) {

            float   dx = p -> pos.x - e -> pos.x;
            float   dy = (p -> pos.y + 0.8f) - (e -> pos.y + 0.8f);
            float   dz = p -> pos.z - e -> pos.z;
            float   r  = e -> radius + w -> cfg.player_radius + 0.25f;

            if ((dx * dx) + (dy * dy) + (dz * dz) <= (r * r)) {

                if (e -> type == ENT_CRYSTAL) {

                    e -> active = 0;
                    ++w -> items_collected;
                    world_add_var(w, "score", 100);
                    world_set_var(w, "crystals", w -> items_collected);

                    if (e -> light_idx >= 0 && e -> light_idx < w -> light_count) {

                        w -> lights[e -> light_idx].active = 0;

                    }

                    if (sfx == WORLD_SFX_NONE) { sfx = WORLD_SFX_PICKUP; }

                    if (out_msg) { str_copy_w(out_msg, msg_len, "CRYSTAL COLLECTED +100"); }

                } else if (e -> type == ENT_PICKUP) {

                    e -> active = 0;
                    e -> timer  = e -> respawn_time;
                    world_add_var(w, e -> var_name, e -> amount);
                    world_track_var(w, e -> var_name, 1);

                    if (str_icmp_w(e -> var_name, "health") == 0 &&
                        world_get_var(w, "health", 100) > 100) {

                        world_set_var(w, "health", 100);

                    }

                    if (sfx == WORLD_SFX_NONE) { sfx = WORLD_SFX_PICKUP; }

                    if (out_msg) { sprintf(out_msg, "GOT %+d %s", e -> amount, e -> var_name); }

                } else if (e -> type == ENT_GOAL && !w -> goal_reached) {

                    w -> goal_reached = 1;
                    w -> phase        = PHASE_VICTORY;
                    world_add_var(w, "score", 500);
                    sfx = WORLD_SFX_GOAL;

                    if (out_msg) { str_copy_w(out_msg, msg_len, "STAGE COMPLETE!"); }

                }

            }

        } else if (e -> type == ENT_JUMPPAD) {

            float   dx = p -> pos.x - e -> pos.x;
            float   dy = p -> pos.y - e -> pos.y;
            float   dz = p -> pos.z - e -> pos.z;

            if ((dx * dx) + (dz * dz) <= (e -> radius * e -> radius) &&
                dy >= -0.35f && dy <= 1.0f &&
                e -> timer <= 0.0f) {

                p -> vel       = e -> move_delta;
                p -> on_ground = 0;
                e -> timer     = 0.25f;
                sfx            = WORLD_SFX_JUMPPAD;

                if (out_msg) { str_copy_w(out_msg, msg_len, "BOOST PAD!"); }

            }

        } else if (e -> type == ENT_TELEPORTER) {

            float   dx = p -> pos.x - e -> pos.x;
            float   dy = p -> pos.y - e -> pos.y;
            float   dz = p -> pos.z - e -> pos.z;

            if ((dx * dx) + (dz * dz) <= (e -> radius * e -> radius) &&
                dy >= -0.4f && dy <= 1.2f &&
                e -> timer <= 0.0f) {

                p -> pos       = e -> dest;
                p -> vel.y     = 0.0f;
                e -> timer     = 0.65f;
                sfx            = WORLD_SFX_TELEPORT;

                if (out_msg) { str_copy_w(out_msg, msg_len, "TELEPORTED!"); }

            }

        } else if (e -> type == ENT_TRIGGER) {

            if (point_in_entity_box(p -> pos, e, w -> cfg.player_radius, 0.2f)) {

                world_fire_event(w, p, e -> target);

                if (e -> once) { e -> active = 0; }
                else           { e -> timer  = 1.0f; }

            }

        } else if (e -> type == ENT_HAZARD) {

            if (e -> timer <= 0.0f &&
                !p -> god_mode &&
                point_in_entity_box(p -> pos, e, w -> cfg.player_radius, 0.1f)) {

                int     hp = world_get_var(w, "health", 100) - e -> amount;

                if (hp < 0) { hp = 0; }

                world_set_var(w, "health", hp);
                world_track_var(w, "health", 1);
                e -> timer      = (e -> cooldown > 0.1f) ? e -> cooldown : 0.5f;
                p -> hurt_timer = 0.25f;
                sfx             = WORLD_SFX_HURT;

                if (hp <= 0) { w -> phase = PHASE_GAMEOVER; }

                if (out_msg) { str_copy_w(out_msg, msg_len, "HAZARD DAMAGE!"); }

            }

        } else if (e -> type == ENT_NPC) {

            Vec3    to_p = v3_sub(p -> pos, e -> pos);
            float   dist = v3_len(to_p);
            int     sees = 0;

            if (dist < 16.0f && dist > 0.1f) {

                Vec3    ori = v3_add(e -> pos, v3_make(0.0f, 1.0f, 0.0f));
                Vec3    tgt = v3_add(p -> pos, v3_make(0.0f, 1.0f, 0.0f));
                Vec3    dir = v3_norm(v3_sub(tgt, ori));
                Ray3    lray;

                lray.origin = ori;
                lray.dir    = dir;
                sees        = !world_raycast(w, lray, dist - 0.3f, NULL, NULL);

            }

            if (sees && dist < 13.0f) {

                Vec3    hdir = v3_norm(v3_make(to_p.x, 0.0f, to_p.z));

                if (dist > 2.4f && e -> speed > 0.1f) {

                    Vec3    np = v3_add(e -> pos, v3_scale(hdir, e -> speed * dt));
                    Ray3    wray;

                    wray.origin = v3_add(e -> pos, v3_make(0.0f, 0.8f, 0.0f));
                    wray.dir    = hdir;

                    if (!world_raycast(w, wray, 0.85f, NULL, NULL)) {

                        e -> pos = np;

                    }

                }

                if (e -> timer <= 0.0f) {

                    Vec3    muzzle = v3_add(e -> pos, v3_make(0.0f, 1.05f, 0.0f));
                    Vec3    shot_d = v3_norm(v3_sub(v3_add(p -> pos, v3_make(0.0f, 0.9f, 0.0f)),
                                                    muzzle));

                    spawn_projectile(w,
                                     muzzle,
                                     v3_scale(shot_d, 13.5f),
                                     2,
                                     12,
                                     PACK_RGB(255, 70, 50));
                    e -> timer = 1.35f;

                }

            } else if (v3_len_sq(e -> move_delta) > 0.05f && e -> speed > 0.1f) {

                float   t   = 0.5f - (0.5f * (float)cos((double)((float)e -> state * 0.01f + e -> timer)));
                Vec3    dst = e -> state
                              ? v3_add(e -> base_pos, e -> move_delta)
                              : e -> base_pos;
                Vec3    df  = v3_sub(dst, e -> pos);
                float   dl  = v3_len(df);

                (void)t;

                if (dl < 0.25f) {

                    e -> state = !e -> state;

                } else {

                    e -> pos = v3_add(e -> pos, v3_scale(df, (e -> speed * 0.65f * dt) / dl));

                }

            }

        } else if (e -> type == ENT_PROJECTILE) {

            float   step_d;
            Vec3    dir;
            float   hit_t;
            int     hit_b;
            int     j;

            if (e -> timer <= 0.0f) {

                e -> active = 0;
                continue;

            }

            step_d = v3_len(e -> vel) * dt;
            dir    = (step_d > 0.0001f) ? v3_norm(e -> vel) : v3_make(0.0f, 0.0f, 1.0f);

            if (e -> owner == 1) {

                for (j = 0; j < w -> entity_count; ++j) {

                    WorldEntity    *npc = &w -> entities[j];
                    Vec3            nc;
                    float           r2;

                    if (!npc -> active || npc -> type != ENT_NPC) { continue; }

                    nc = v3_add(npc -> pos, v3_make(0.0f, 0.85f, 0.0f));
                    r2 = (npc -> radius + 0.30f) * (npc -> radius + 0.30f);

                    if (v3_len_sq(v3_sub(e -> pos, nc)) <= r2) {

                        e -> active  = 0;
                        npc -> hp   -= e -> amount;
                        sfx          = WORLD_SFX_KILL;

                        if (npc -> hp <= 0) {

                            npc -> active = 0;
                            world_add_var(w, "score", 200);
                            world_fire_event(w, p, npc -> target);

                            if (out_msg) { str_copy_w(out_msg, msg_len, "DRONE DESTROYED +200"); }

                        } else if (out_msg) {

                            sprintf(out_msg, "HIT! DRONE HP: %d", npc -> hp);

                        }

                        break;

                    }

                }

                if (!e -> active) { continue; }

                {

                    Ray3    pray;

                    pray.origin = e -> pos;
                    pray.dir    = dir;

                    if (phys_raycast(&w -> phys, pray, step_d + 0.15f, &hit_b, &hit_t, NULL) &&
                        hit_b >= 0) {

                        phys_apply_impulse_at(&w -> phys.bodies[hit_b],
                                              v3_scale(dir, 18.0f),
                                              v3_add(e -> pos, v3_scale(dir, hit_t)));
                        e -> active = 0;
                        sfx = WORLD_SFX_GRAB;
                        continue;

                    }

                }

            } else {

                Vec3    pc = v3_add(p -> pos, v3_make(0.0f, 0.9f, 0.0f));

                if (!p -> god_mode &&
                    v3_len_sq(v3_sub(e -> pos, pc)) <= 0.42f * 0.42f) {

                    int     hp = world_get_var(w, "health", 100) - e -> amount;

                    if (hp < 0) { hp = 0; }

                    world_set_var(w, "health", hp);
                    world_track_var(w, "health", 1);
                    e -> active     = 0;
                    p -> hurt_timer = 0.25f;
                    sfx             = WORLD_SFX_HURT;

                    if (hp <= 0) { w -> phase = PHASE_GAMEOVER; }

                    if (out_msg) { str_copy_w(out_msg, msg_len, "TAKEN DAMAGE!"); }

                    continue;

                }

            }

            {

                Ray3    wray;

                wray.origin = e -> pos;
                wray.dir    = dir;

                if (world_raycast(w, wray, step_d + 0.05f, NULL, NULL)) {

                    e -> active = 0;
                    continue;

                }

            }

            e -> pos = v3_add(e -> pos, v3_scale(e -> vel, dt));

        }

    }

    eval_rules(w, p);

    if (w -> event_msg[0] && out_msg && !out_msg[0]) {

        str_copy_w(out_msg, msg_len, w -> event_msg);
        w -> event_msg[0] = '\0';

    }

    return sfx;

}

int world_update_items(World *w, const Player *p) {

    int     i;

    if (!w || !p || !w -> loaded) { return 0; }

    for (i = 0; i < w -> entity_count; ++i) {

        WorldEntity    *e  = (WorldEntity *)&w -> entities[i];
        float           dx;
        float           dy;
        float           dz;
        float           r;

        if (!e -> active) { continue; }

        if (e -> type != ENT_CRYSTAL && e -> type != ENT_GOAL) { continue; }

        dx = p -> pos.x - e -> pos.x;
        dy = (p -> pos.y + 0.8f) - (e -> pos.y + 0.8f);
        dz = p -> pos.z - e -> pos.z;
        r  = e -> radius + w -> cfg.player_radius + 0.25f;

        if ((dx * dx) + (dy * dy) + (dz * dz) <= (r * r)) {

            if (e -> type == ENT_CRYSTAL) {

                e -> active = 0;
                ++w -> items_collected;

                if (e -> light_idx >= 0 && e -> light_idx < w -> light_count) {

                    w -> lights[e -> light_idx].active = 0;

                }

                return 1;

            } else if (e -> type == ENT_GOAL && !w -> goal_reached) {

                w -> goal_reached = 1;

                return 2;

            }

        }

    }

    return 0;

}

static float collider_top_at(const WorldCollider *c, float x, float z) {

    float   t;

    if (c -> type == COL_BOX) { return c -> bounds.max.y; }

    if (c -> ramp_dir == 0) {

        float   span = c -> bounds.max.x - c -> bounds.min.x;

        t = (span > 0.001f) ? ((x - c -> bounds.min.x) / span) : 0.0f;

    } else if (c -> ramp_dir == 1) {

        float   span = c -> bounds.max.x - c -> bounds.min.x;

        t = (span > 0.001f) ? ((c -> bounds.max.x - x) / span) : 0.0f;

    } else if (c -> ramp_dir == 2) {

        float   span = c -> bounds.max.z - c -> bounds.min.z;

        t = (span > 0.001f) ? ((z - c -> bounds.min.z) / span) : 0.0f;

    } else {

        float   span = c -> bounds.max.z - c -> bounds.min.z;

        t = (span > 0.001f) ? ((c -> bounds.max.z - z) / span) : 0.0f;

    }

    if (t < 0.0f) { t = 0.0f; }
    if (t > 1.0f) { t = 1.0f; }

    return c -> bounds.min.y + ((c -> bounds.max.y - c -> bounds.min.y) * t);

}

static int circle_overlaps_aabb_xz(float x, float z, float rad, AABB3 box) {

    float   qx = x;
    float   qz = z;
    float   dx;
    float   dz;

    if (qx < box.min.x) { qx = box.min.x; }
    if (qx > box.max.x) { qx = box.max.x; }
    if (qz < box.min.z) { qz = box.min.z; }
    if (qz > box.max.z) { qz = box.max.z; }

    dx = x - qx;
    dz = z - qz;

    return ((dx * dx) + (dz * dz)) < (rad * rad);

}

static int can_stand_at(const World *w, float x, float y, float z, float rad, float h) {

    int     i;

    for (i = 0; i < w -> col_count; ++i) {

        const WorldCollider *c = &w -> colliders[i];
        float               top_y;

        if (!c -> solid) { continue; }

        if (!circle_overlaps_aabb_xz(x, z, rad - 0.02f, c -> bounds)) { continue; }

        top_y = collider_top_at(c, x, z);

        if (y + h > c -> bounds.min.y + 0.04f && y < top_y - 0.04f) { return 0; }

    }

    return 1;

}

static void resolve_horizontal_3d(const World *w, Player *p, float rad, float ph, float step_h) {

    int     i;

    for (i = 0; i < w -> col_count; ++i) {

        const WorldCollider *c = &w -> colliders[i];
        float               top_y;
        float               qx;
        float               qz;
        float               dx;
        float               dz;
        float               dist_sq;

        if (!c -> solid) { continue; }

        if (p -> pos.y + ph <= c -> bounds.min.y + 0.02f) { continue; }

        top_y = collider_top_at(c, p -> pos.x, p -> pos.z);

        if (p -> pos.y >= top_y - 0.02f) { continue; }

        if (!circle_overlaps_aabb_xz(p -> pos.x, p -> pos.z, rad, c -> bounds)) { continue; }

        if (p -> on_ground &&
            top_y > p -> pos.y &&
            top_y <= p -> pos.y + step_h &&
            can_stand_at(w, p -> pos.x, top_y, p -> pos.z, rad, ph)) {

            p -> pos.y = top_y;
            continue;

        }

        qx = p -> pos.x;
        qz = p -> pos.z;

        if (qx < c -> bounds.min.x) { qx = c -> bounds.min.x; }
        if (qx > c -> bounds.max.x) { qx = c -> bounds.max.x; }
        if (qz < c -> bounds.min.z) { qz = c -> bounds.min.z; }
        if (qz > c -> bounds.max.z) { qz = c -> bounds.max.z; }

        dx      = p -> pos.x - qx;
        dz      = p -> pos.z - qz;
        dist_sq = (dx * dx) + (dz * dz);

        if (dist_sq > 0.000001f && dist_sq < (rad * rad)) {

            float   dist = (float)sqrt((double)dist_sq);
            float   pen  = rad - dist;
            float   nx   = dx / dist;
            float   nz   = dz / dist;
            float   vn;

            p -> pos.x += nx * pen;
            p -> pos.z += nz * pen;
            vn          = (p -> vel.x * nx) + (p -> vel.z * nz);

            if (vn < 0.0f) {

                p -> vel.x -= vn * nx;
                p -> vel.z -= vn * nz;

            }

        } else if (dist_sq <= 0.000001f) {

            float   dl = p -> pos.x - c -> bounds.min.x;
            float   dr = c -> bounds.max.x - p -> pos.x;
            float   dt = p -> pos.z - c -> bounds.min.z;
            float   db = c -> bounds.max.z - p -> pos.z;
            float   m  = dl;
            int     side = 0;

            if (dr < m) { m = dr; side = 1; }
            if (dt < m) { m = dt; side = 2; }
            if (db < m) { side = 3; }

            if (side == 0)      { p -> pos.x = c -> bounds.min.x - rad; p -> vel.x = 0.0f; }
            else if (side == 1) { p -> pos.x = c -> bounds.max.x + rad; p -> vel.x = 0.0f; }
            else if (side == 2) { p -> pos.z = c -> bounds.min.z - rad; p -> vel.z = 0.0f; }
            else                { p -> pos.z = c -> bounds.max.z + rad; p -> vel.z = 0.0f; }

        }

    }

}

void player_init(Player *p, const World *w) {

    if (!p) { return; }

    memset(p, 0, sizeof(*p));

    if (w && w -> loaded) {

        p -> pos = v3_make(w -> spawn_x, w -> spawn_y, w -> spawn_z);
        p -> yaw = w -> spawn_yaw;

    } else {

        p -> pos = v3_make(2.5f, 0.0f, 2.5f);
        p -> yaw = 0.0f;

    }

    p -> on_ground     = 1;
    p -> ground_entity = -1;
    p -> held_body     = -1;
    p -> held_dist     = 2.2f;
    p -> eye_offset    = (w && w -> cfg.eye_height > 0.2f) ? w -> cfg.eye_height : 1.48f;

}

void player_update(Player *p,
                   World *w,
                   const InputState *in,
                   float dt,
                   float sens_mult,
                   int invert_y,
                   int smooth_mouse) {

    float   sens;
    float   max_pitch;
    float   alpha;
    float   look_dx;
    float   look_dy;
    float   two_pi;
    float   sin_y;
    float   cos_y;
    float   wx;
    float   wz;
    float   wy;
    float   max_speed;
    float   rad;
    float   ph;
    float   step_h;
    float   prev_y;
    int     was_ground;
    int     want_jump;
    int     want_crouch;
    float   stand_h;
    float   crouch_h;
    float   stand_eye;
    float   crouch_eye;
    float   target_eye;

    if (!p || !w || !in || dt <= 0.0f) { return; }

    sens      = w -> cfg.mouse_sens * sens_mult;
    max_pitch = DEG2RAD(85.0f);
    two_pi    = PI * 2.0f;

    if (smooth_mouse && w -> cfg.mouse_smooth > 0.01f) {

        float   s = w -> cfg.mouse_smooth;

        if (s > 0.90f) { s = 0.90f; }

        alpha = 1.0f - (float)pow((double)s, (double)(dt * 60.0f));

        if (alpha < 0.08f) { alpha = 0.08f; }
        if (alpha > 1.0f)  { alpha = 1.0f;  }

    } else {

        alpha = 1.0f;

    }

    p -> smooth_dx += ((float)in -> mouse_dx - p -> smooth_dx) * alpha;
    p -> smooth_dy += ((float)in -> mouse_dy - p -> smooth_dy) * alpha;

    if (p -> smooth_dx > -0.001f && p -> smooth_dx < 0.001f) { p -> smooth_dx = 0.0f; }
    if (p -> smooth_dy > -0.001f && p -> smooth_dy < 0.001f) { p -> smooth_dy = 0.0f; }

    look_dx = p -> smooth_dx;
    look_dy = p -> smooth_dy;

    p -> yaw   += look_dx * sens;
    p -> pitch += (invert_y ? look_dy : -look_dy) * sens;

    if (in -> keys[KEY_LEFT])  { p -> yaw -= 2.3f * dt; }
    if (in -> keys[KEY_RIGHT]) { p -> yaw += 2.3f * dt; }

    while (p -> yaw <  0.0f)   { p -> yaw += two_pi; }
    while (p -> yaw >= two_pi) { p -> yaw -= two_pi; }

    if (p -> pitch >  max_pitch) { p -> pitch =  max_pitch; }
    if (p -> pitch < -max_pitch) { p -> pitch = -max_pitch; }

    if (in -> pressed[KEY_F]) { p -> flashlight = !p -> flashlight; }

    rad        = w -> cfg.player_radius;
    stand_h    = w -> cfg.player_height;
    crouch_h   = stand_h * 0.62f;
    stand_eye  = (w -> cfg.eye_height > 0.2f) ? w -> cfg.eye_height : 1.48f;
    crouch_eye = stand_eye * 0.60f;
    want_crouch = (!p -> noclip) && (in -> keys[KEY_CTRL] || in -> keys[KEY_C]);

    if (want_crouch) {

        p -> crouched = 1;

    } else if (p -> crouched) {

        if (can_stand_at(w, p -> pos.x, p -> pos.y, p -> pos.z, rad, stand_h)) {

            p -> crouched = 0;

        }

    }

    ph         = p -> crouched ? crouch_h : stand_h;
    target_eye = p -> crouched ? crouch_eye : stand_eye;
    p -> eye_offset += (target_eye - p -> eye_offset) * (dt * 14.0f > 1.0f ? 1.0f : dt * 14.0f);

    max_speed  = in -> keys[KEY_SHIFT] ? w -> cfg.sprint_speed : w -> cfg.move_speed;

    if (p -> crouched) { max_speed *= 0.56f; }

    sin_y = (float)sin((double)p -> yaw);
    cos_y = (float)cos((double)p -> yaw);
    wx    = 0.0f;
    wz    = 0.0f;
    wy    = 0.0f;

    if (in -> keys[KEY_W] || in -> keys[KEY_UP])   { wx += sin_y; wz += cos_y; }
    if (in -> keys[KEY_S] || in -> keys[KEY_DOWN]) { wx -= sin_y; wz -= cos_y; }
    if (in -> keys[KEY_D])                         { wx += cos_y; wz -= sin_y; }
    if (in -> keys[KEY_A])                         { wx -= cos_y; wz += sin_y; }

    if (in -> joy_connected) {

        if (in -> joy_axes[1] < -0.15f || in -> joy_axes[1] > 0.15f) {

            wx -= sin_y * in -> joy_axes[1];
            wz -= cos_y * in -> joy_axes[1];

        }

        if (in -> joy_axes[0] < -0.15f || in -> joy_axes[0] > 0.15f) {

            wx += cos_y * in -> joy_axes[0];
            wz -= sin_y * in -> joy_axes[0];

        }

    }

    if (p -> noclip) {

        float   cos_p = (float)cos((double)p -> pitch);
        float   sin_p = (float)sin((double)p -> pitch);
        float   fx    = 0.0f;
        float   fz    = 0.0f;
        float   fly_s = max_speed * 1.4f;

        if (in -> keys[KEY_W] || in -> keys[KEY_UP]) {

            fx += sin_y * cos_p;
            wy += sin_p;
            fz += cos_y * cos_p;

        }

        if (in -> keys[KEY_S] || in -> keys[KEY_DOWN]) {

            fx -= sin_y * cos_p;
            wy -= sin_p;
            fz -= cos_y * cos_p;

        }

        if (in -> keys[KEY_D])     { fx += cos_y; fz -= sin_y; }
        if (in -> keys[KEY_A])     { fx -= cos_y; fz += sin_y; }
        if (in -> keys[KEY_SPACE]) { wy += 1.0f; }
        if (in -> keys[KEY_CTRL])  { wy -= 1.0f; }

        {

            float   len_sq = (fx * fx) + (wy * wy) + (fz * fz);

            if (len_sq > 0.0001f) {

                float   inv = 1.0f / (float)sqrt((double)len_sq);

                fx *= inv * fly_s;
                wy *= inv * fly_s;
                fz *= inv * fly_s;

            }

            p -> vel.x = fx;
            p -> vel.y = wy;
            p -> vel.z = fz;
            p -> pos   = v3_add(p -> pos, v3_scale(p -> vel, dt));

        }

        p -> bob_amp = 0.0f;

        return;

    }

    if (wx != 0.0f || wz != 0.0f) {

        float   inv = 1.0f / (float)sqrt((double)((wx * wx) + (wz * wz)));

        wx *= inv;
        wz *= inv;

    }

    if (in -> pressed[KEY_SPACE]) {

        p -> jump_buffer = 0.14f;

    } else if (p -> jump_buffer > 0.0f) {

        p -> jump_buffer -= dt;

        if (p -> jump_buffer < 0.0f) { p -> jump_buffer = 0.0f; }

    }

    if (p -> on_ground) {

        p -> coyote_timer = 0.09f;

    } else if (p -> coyote_timer > 0.0f) {

        p -> coyote_timer -= dt;

        if (p -> coyote_timer < 0.0f) { p -> coyote_timer = 0.0f; }

    }

    want_jump = (in -> keys[KEY_SPACE] != 0) || (p -> jump_buffer > 0.0f);

    {

        float   fric    = (w -> cfg.friction     > 0.1f) ? w -> cfg.friction     : 6.5f;
        float   g_acc   = (w -> cfg.ground_accel > 0.1f) ? w -> cfg.ground_accel : 11.0f;
        float   a_acc   = (w -> cfg.air_accel    > 0.1f) ? w -> cfg.air_accel    : 12.0f;
        float   a_cap   = (w -> cfg.air_cap      > 0.1f) ? w -> cfg.air_cap      : 1.05f;
        float   cur_spd = (float)sqrt((double)((p -> vel.x * p -> vel.x) +
                                               (p -> vel.z * p -> vel.z)));

        if (p -> on_ground && !want_jump && cur_spd > 0.0001f) {

            float   ctrl    = (cur_spd < 1.8f) ? 1.8f : cur_spd;
            float   drop    = ctrl * fric * dt;
            float   new_spd = cur_spd - drop;

            if (new_spd < 0.0f) { new_spd = 0.0f; }

            p -> vel.x *= new_spd / cur_spd;
            p -> vel.z *= new_spd / cur_spd;

        }

        if (wx != 0.0f || wz != 0.0f) {

            float   cap_spd  = p -> on_ground ? max_speed : ((max_speed > a_cap) ? a_cap : max_speed);
            float   cur_proj = (p -> vel.x * wx) + (p -> vel.z * wz);
            float   add_spd  = cap_spd - cur_proj;

            if (add_spd > 0.0f) {

                float   acc       = p -> on_ground ? g_acc : a_acc;
                float   accel_spd = acc * dt * max_speed;

                if (accel_spd > add_spd) { accel_spd = add_spd; }

                p -> vel.x += accel_spd * wx;
                p -> vel.z += accel_spd * wz;

            }

        }

    }

    step_h     = w -> cfg.step_height;
    was_ground = p -> on_ground;
    prev_y     = p -> pos.y;

    if (want_jump && (p -> on_ground || p -> coyote_timer > 0.0f)) {

        p -> vel.y        = w -> cfg.jump_vel;
        p -> on_ground    = 0;
        p -> jump_buffer  = 0.0f;
        p -> coyote_timer = 0.0f;
        was_ground        = 0;

    }

    {

        float   disp_x = p -> vel.x * dt;
        float   disp_z = p -> vel.z * dt;
        float   dist   = (float)sqrt((double)((disp_x * disp_x) + (disp_z * disp_z)));
        int     steps  = 1;
        int     s;

        if (dist > rad * 0.35f) {

            steps = (int)(dist / (rad * 0.35f)) + 1;

            if (steps > 8) { steps = 8; }

        }

        for (s = 0; s < steps; ++s) {

            p -> pos.x += disp_x / (float)steps;
            p -> pos.z += disp_z / (float)steps;
            resolve_horizontal_3d(w, p, rad, ph, step_h);

        }

    }

    p -> vel.y    -= w -> cfg.gravity * dt;
    p -> pos.y    += p -> vel.y * dt;
    p -> on_ground = 0;

    {

        int     i;
        float   best_floor = -10000.0f;
        int     found_floor = 0;

        for (i = 0; i < w -> col_count; ++i) {

            const WorldCollider *c = &w -> colliders[i];
            float               top_y;

            if (!c -> solid) { continue; }

            if (!circle_overlaps_aabb_xz(p -> pos.x, p -> pos.z, rad - 0.02f, c -> bounds)) {

                continue;

            }

            top_y = collider_top_at(c, p -> pos.x, p -> pos.z);

            if (p -> vel.y <= 0.0f &&
                prev_y >= top_y - 0.25f &&
                p -> pos.y <= top_y + (was_ground ? 0.18f : 0.02f)) {

                if (!found_floor || top_y > best_floor) {

                    best_floor  = top_y;
                    found_floor = 1;

                }

            }

            if (p -> vel.y > 0.0f &&
                prev_y + ph <= c -> bounds.min.y + 0.10f &&
                p -> pos.y + ph > c -> bounds.min.y) {

                p -> pos.y = c -> bounds.min.y - ph;
                p -> vel.y = 0.0f;

            }

        }

        if (found_floor) {

            p -> pos.y     = best_floor;
            p -> vel.y     = 0.0f;
            p -> on_ground = 1;

        }

        phys_interact_player(&w -> phys,
                             &p -> pos,
                             &p -> vel,
                             rad,
                             ph,
                             &p -> on_ground,
                             dt);

        if (p -> pos.y < -18.0f) {

            p -> pos = v3_make(w -> spawn_x, w -> spawn_y, w -> spawn_z);
            p -> vel = v3_make(0.0f, 0.0f, 0.0f);

        }

    }

    {

        float   hspeed = (float)sqrt((double)((p -> vel.x * p -> vel.x) +
                                              (p -> vel.z * p -> vel.z)));

        if (p -> on_ground && hspeed > 0.3f) {

            float   target_amp = (hspeed / w -> cfg.sprint_speed) * 0.045f;

            p -> walk_bob += dt * (4.0f + (hspeed * 1.3f));
            p -> bob_amp  += (target_amp - p -> bob_amp) * 0.2f;

        } else {

            p -> bob_amp *= 0.85f;

        }

    }

}

Vec3 player_eye_pos(const Player *p) {

    Vec3    eye;
    float   eo;

    if (!p) { return v3_make(0.0f, 0.0f, 0.0f); }

    eo     = (p -> eye_offset > 0.2f) ? p -> eye_offset : 1.48f;
    eye    = p -> pos;
    eye.y += eo + ((float)sin((double)p -> walk_bob) * p -> bob_amp);

    return eye;

}

static void draw_local_box(Framebuffer *fb,
                           ZBuffer *zb,
                           PostBuffer *pb,
                           Mat4 model,
                           Mat4 view,
                           Mat4 proj,
                           float hx,
                           float hy,
                           float hz,
                           u32 color,
                           int emissive,
                           const RastConfig *rcfg,
                           RastStats *stats) {

    static const int g_bf[6][4] = {

        { 0, 1, 3, 2 },
        { 4, 6, 7, 5 },
        { 1, 5, 7, 3 },
        { 0, 2, 6, 4 },
        { 2, 3, 7, 6 },
        { 0, 4, 5, 1 }

    };

    Vec3    v[8];
    int     f;

    v[0] = v3_make(-hx, -hy, -hz);
    v[1] = v3_make(-hx, -hy,  hz);
    v[2] = v3_make(-hx,  hy, -hz);
    v[3] = v3_make(-hx,  hy,  hz);
    v[4] = v3_make( hx, -hy, -hz);
    v[5] = v3_make( hx, -hy,  hz);
    v[6] = v3_make( hx,  hy, -hz);
    v[7] = v3_make( hx,  hy,  hz);

    for (f = 0; f < 6; ++f) {

        rast_tri_flat(fb, zb, pb, model, view, proj,
                      v[g_bf[f][0]], v[g_bf[f][1]], v[g_bf[f][2]],
                      color, emissive, rcfg, stats);
        rast_tri_flat(fb, zb, pb, model, view, proj,
                      v[g_bf[f][0]], v[g_bf[f][2]], v[g_bf[f][3]],
                      color, emissive, rcfg, stats);

    }

}

static void draw_octahedron(Framebuffer *fb,
                            ZBuffer *zb,
                            PostBuffer *pb,
                            Mat4 model,
                            Mat4 view,
                            Mat4 proj,
                            float r,
                            u32 color,
                            int emissive,
                            const RastConfig *rcfg,
                            RastStats *stats) {

    Vec3    top;
    Vec3    bot;
    Vec3    ring[4];
    int     i;

    top     = v3_make( 0.0f,  r,    0.0f);
    bot     = v3_make( 0.0f, -r,    0.0f);
    ring[0] = v3_make( 0.0f,  0.0f, -r);
    ring[1] = v3_make( r,     0.0f,  0.0f);
    ring[2] = v3_make( 0.0f,  0.0f,  r);
    ring[3] = v3_make(-r,     0.0f,  0.0f);

    for (i = 0; i < 4; ++i) {

        int     next = (i + 1) & 3;

        rast_tri_flat(fb, zb, pb, model, view, proj,
                      top, ring[next], ring[i], color, emissive, rcfg, stats);
        rast_tri_flat(fb, zb, pb, model, view, proj,
                      bot, ring[i], ring[next], color, emissive, rcfg, stats);

    }

}

static int gather_surface_lights(const WorldSurface *s,
                                 const DynLight *all_lights,
                                 int total_lights,
                                 DynLight *out,
                                 int max_out) {

    int     i;
    int     count;

    count = 0;

    for (i = 0; i < total_lights && count < max_out; ++i) {

        const DynLight *dl = &all_lights[i];
        float           qx;
        float           qy;
        float           qz;
        float           dx;
        float           dy;
        float           dz;

        if (!dl -> active) { continue; }

        if (dl -> style == 0 && !dl -> is_spot) { continue; }

        qx = dl -> pos.x;
        qy = dl -> pos.y;
        qz = dl -> pos.z;

        if (qx < s -> bounds.min.x) { qx = s -> bounds.min.x; }
        if (qx > s -> bounds.max.x) { qx = s -> bounds.max.x; }
        if (qy < s -> bounds.min.y) { qy = s -> bounds.min.y; }
        if (qy > s -> bounds.max.y) { qy = s -> bounds.max.y; }
        if (qz < s -> bounds.min.z) { qz = s -> bounds.min.z; }
        if (qz > s -> bounds.max.z) { qz = s -> bounds.max.z; }

        dx = dl -> pos.x - qx;
        dy = dl -> pos.y - qy;
        dz = dl -> pos.z - qz;

        if (((dx * dx) + (dy * dy) + (dz * dz)) <= (dl -> radius * dl -> radius)) {

            if (!dl -> is_spot) {

                float   plane_d = v3_dot(s -> normal, v3_sub(dl -> pos, s -> v[0]));

                if (plane_d < -0.15f) { continue; }

            } else {

                Vec3    sc   = v3_sub(s -> center, dl -> pos);
                Vec3    half = v3_scale(v3_sub(s -> bounds.max, s -> bounds.min), 0.5f);
                float   sr   = v3_len(half);

                if (v3_dot(sc, dl -> dir) < -sr) { continue; }

            }

            out[count++] = *dl;

        }

    }

    return count;

}

static void render_surface(const World *w,
                           const WorldSurface *s,
                           Framebuffer *fb,
                           ZBuffer *zb,
                           PostBuffer *pb,
                           const DynLight *all_lights,
                           int total_lights,
                           const Frustum *frustum,
                           Vec3 cam_pos,
                           Mat4 view,
                           Mat4 proj,
                           const RastConfig *rcfg,
                           RastStats *stats) {

    DynLight    local_lights[8];
    int         lcount;
    Mat4        ident;
    ShadedVert  sv[4];
    int         k;
    const Texture *tex;

    if (v3_dot(s -> normal, v3_sub(cam_pos, s -> v[0])) <= 0.0f) {

        if (stats) { stats -> tris_backface_culled += (s -> is_tri ? 1u : 2u); }

        return;

    }

    if (!frustum_test_aabb(frustum, s -> bounds)) {

        if (stats) { stats -> tris_frustum_culled += (s -> is_tri ? 1u : 2u); }

        return;

    }

    ident  = m4_identity();
    tex    = &w -> textures[s -> tex_id].tex;
    lcount = gather_surface_lights(s, all_lights, total_lights, local_lights, 4);

    for (k = 0; k < 4; ++k) {

        sv[k].pos = s -> v[k];
        sv[k].u   = s -> u[k];
        sv[k].v   = s -> vt[k];
        sv[k].ao  = s -> ao[k];

    }

    if (s -> is_tri) {

        sv[0].lu = 0.0f; sv[0].lv = 0.0f;
        sv[1].lu = 1.0f; sv[1].lv = 0.0f;
        sv[2].lu = 0.0f; sv[2].lv = 1.0f;

        rast_tri_shaded(fb, zb, pb, tex, &s -> lm, &s -> mat,
                        s -> normal, s -> tangent, s -> bitangent,
                        local_lights, lcount, ident, view, proj,
                        sv[0], sv[1], sv[2], w -> cfg.fog_color, rcfg, stats);

    } else {

        sv[0].lu = 0.0f; sv[0].lv = 0.0f;
        sv[1].lu = 0.0f; sv[1].lv = 1.0f;
        sv[2].lu = 1.0f; sv[2].lv = 1.0f;
        sv[3].lu = 1.0f; sv[3].lv = 0.0f;

        rast_tri_shaded(fb, zb, pb, tex, &s -> lm, &s -> mat,
                        s -> normal, s -> tangent, s -> bitangent,
                        local_lights, lcount, ident, view, proj,
                        sv[0], sv[1], sv[2], w -> cfg.fog_color, rcfg, stats);

        rast_tri_shaded(fb, zb, pb, tex, &s -> lm, &s -> mat,
                        s -> normal, s -> tangent, s -> bitangent,
                        local_lights, lcount, ident, view, proj,
                        sv[0], sv[2], sv[3], w -> cfg.fog_color, rcfg, stats);

    }

}

static void render_bvh_node(const World *w,
                            int node_idx,
                            Framebuffer *fb,
                            ZBuffer *zb,
                            PostBuffer *pb,
                            const DynLight *all_lights,
                            int total_lights,
                            const Frustum *frustum,
                            Vec3 cam_pos,
                            Mat4 view,
                            Mat4 proj,
                            const RastConfig *rcfg,
                            RastStats *stats) {

    const WorldBvhNode *node;
    int                 i;

    if (node_idx < 0 || node_idx >= w -> bvh_count) { return; }

    node = &w -> bvh_nodes[node_idx];

    if (!frustum_test_aabb(frustum, node -> bounds)) { return; }

    if (node -> count > 0) {

        for (i = 0; i < node -> count; ++i) {

            int     sidx = w -> bvh_indices[node -> first + i];

            render_surface(w,
                           &w -> surfs[sidx],
                           fb,
                           zb,
                           pb,
                           all_lights,
                           total_lights,
                           frustum,
                           cam_pos,
                           view,
                           proj,
                           rcfg,
                           stats);

        }

        return;

    }

    {

        int     first  = node -> left;
        int     second = node -> right;

        if (first >= 0 && second >= 0) {

            Vec3    c0 = v3_scale(v3_add(w -> bvh_nodes[first].bounds.min,
                                         w -> bvh_nodes[first].bounds.max), 0.5f);
            Vec3    c1 = v3_scale(v3_add(w -> bvh_nodes[second].bounds.min,
                                         w -> bvh_nodes[second].bounds.max), 0.5f);

            if (v3_len_sq(v3_sub(c1, cam_pos)) < v3_len_sq(v3_sub(c0, cam_pos))) {

                int     tmp = first;

                first  = second;
                second = tmp;

            }

        }

        render_bvh_node(w, first, fb, zb, pb, all_lights, total_lights,
                        frustum, cam_pos, view, proj, rcfg, stats);
        render_bvh_node(w, second, fb, zb, pb, all_lights, total_lights,
                        frustum, cam_pos, view, proj, rcfg, stats);

    }

}

void world_render(const World *w,
                  Framebuffer *fb,
                  ZBuffer *zb,
                  PostBuffer *pb,
                  const Player *player,
                  Mat4 view,
                  Mat4 proj,
                  float time_sec,
                  const RastConfig *rcfg,
                  RastStats *stats) {

    Frustum     frustum;
    Vec3        cam_pos;
    DynLight    all_lights[WORLD_MAX_LIGHTS + 1];
    int         total_lights;
    int         i;

    if (!w || !w -> loaded || !fb || !zb) { return; }

    cam_pos = rcfg ? rcfg -> cam_pos : v3_make(0.0f, 1.5f, 0.0f);
    frustum_from_vp(&frustum, m4_mul(proj, view));

    total_lights = w -> light_count;

    if (total_lights > WORLD_MAX_LIGHTS) { total_lights = WORLD_MAX_LIGHTS; }

    for (i = 0; i < total_lights; ++i) { all_lights[i] = w -> lights[i]; }

    if (player && player -> flashlight) {

        float       cp = (float)cos((double)player -> pitch);
        float       sp = (float)sin((double)player -> pitch);
        float       sy = (float)sin((double)player -> yaw);
        float       cy = (float)cos((double)player -> yaw);
        DynLight   *fl = &all_lights[total_lights++];

        memset(fl, 0, sizeof(*fl));
        fl -> pos       = cam_pos;
        fl -> dir       = v3_norm(v3_make(sy * cp, sp, cy * cp));
        fl -> r         = 1.0f;
        fl -> g         = 0.96f;
        fl -> b         = 0.88f;
        fl -> radius    = 18.0f;
        fl -> intensity = 1.65f;
        fl -> style     = 1;
        fl -> active    = 1;
        fl -> is_spot   = 1;
        fl -> cos_cone  = 0.84f;

    }

    if (w -> bvh_count > 0) {

        render_bvh_node(w, 0, fb, zb, pb, all_lights, total_lights,
                        &frustum, cam_pos, view, proj, rcfg, stats);

        for (i = 0; i < w -> surf_count; ++i) {

            if (w -> surfs[i].is_dynamic) {

                render_surface(w, &w -> surfs[i], fb, zb, pb, all_lights, total_lights,
                               &frustum, cam_pos, view, proj, rcfg, stats);

            }

        }

    } else {

        for (i = 0; i < w -> surf_count; ++i) {

            render_surface(w, &w -> surfs[i], fb, zb, pb, all_lights, total_lights,
                           &frustum, cam_pos, view, proj, rcfg, stats);

        }

    }

    for (i = 0; i < w -> entity_count; ++i) {

        const WorldEntity  *e = &w -> entities[i];

        if (!e -> active) { continue; }

        if (e -> type == ENT_CRYSTAL) {

            float   bob = 0.78f + ((float)sin((double)(time_sec * 3.2f + (float)i)) * 0.14f);
            Mat4    tm  = m4_translate(e -> pos.x, e -> pos.y + bob, e -> pos.z);
            Mat4    rm  = m4_rot_y(time_sec * 2.2f + (float)i);

            draw_octahedron(fb, zb, pb, m4_mul(tm, rm), view, proj,
                            e -> radius, e -> color, 1, rcfg, stats);

        } else if (e -> type == ENT_GOAL) {

            float   bob = 1.02f + ((float)sin((double)(time_sec * 2.5f)) * 0.18f);
            Mat4    tm  = m4_translate(e -> pos.x, e -> pos.y + bob, e -> pos.z);
            Mat4    rm  = m4_mul(m4_rot_y(time_sec * 1.6f), m4_rot_x(0.45f));

            draw_octahedron(fb, zb, pb, m4_mul(tm, rm), view, proj,
                            e -> radius, e -> color, 1, rcfg, stats);

        } else if (e -> type == ENT_PROP) {

            Mat4    tm = m4_translate(e -> pos.x, e -> pos.y + e -> radius, e -> pos.z);
            Mat4    rm = m4_rot_y(time_sec * 0.8f + (float)i);

            draw_octahedron(fb, zb, pb, m4_mul(tm, rm), view, proj,
                            e -> radius, e -> color, 0, rcfg, stats);

        } else if (e -> type == ENT_PICKUP) {

            float   bob = 0.72f + ((float)sin((double)(time_sec * 3.5f + (float)i)) * 0.12f);
            Mat4    tm  = m4_translate(e -> pos.x, e -> pos.y + bob, e -> pos.z);
            Mat4    rm  = m4_rot_y(time_sec * 2.4f);

            draw_local_box(fb, zb, pb, m4_mul(tm, rm), view, proj,
                           0.18f, 0.18f, 0.18f, e -> color, 1, rcfg, stats);

        } else if (e -> type == ENT_JUMPPAD) {

            float   pulse = 0.08f + (0.04f * (float)sin((double)(time_sec * 6.0f)));
            Mat4    tm    = m4_translate(e -> pos.x, e -> pos.y + 0.08f + pulse, e -> pos.z);

            draw_local_box(fb, zb, pb, tm, view, proj,
                           e -> radius * 0.65f, 0.06f, e -> radius * 0.65f,
                           e -> color, 1, rcfg, stats);

        } else if (e -> type == ENT_TELEPORTER) {

            Mat4    tm = m4_translate(e -> pos.x, e -> pos.y + 0.9f, e -> pos.z);
            Mat4    rm = m4_rot_y(time_sec * 3.2f);

            draw_octahedron(fb, zb, pb, m4_mul(tm, rm), view, proj,
                            0.46f, e -> color, 1, rcfg, stats);

        } else if (e -> type == ENT_HAZARD) {

            Mat4    tm = m4_translate(e -> pos.x + (e -> size.x * 0.5f),
                                      e -> pos.y + (e -> size.y * 0.5f),
                                      e -> pos.z + (e -> size.z * 0.5f));

            draw_local_box(fb, zb, pb, tm, view, proj,
                           e -> size.x * 0.5f, e -> size.y * 0.5f, e -> size.z * 0.5f,
                           PACK_RGB(255, 85, 25), 1, rcfg, stats);

        } else if (e -> type == ENT_BUTTON) {

            Mat4    ped = m4_translate(e -> pos.x, e -> pos.y + 0.55f, e -> pos.z);
            Mat4    btn = m4_translate(e -> pos.x, e -> pos.y + 1.15f, e -> pos.z);

            draw_local_box(fb, zb, pb, ped, view, proj,
                           0.16f, 0.55f, 0.16f, PACK_RGB(95, 105, 120), 0, rcfg, stats);
            draw_local_box(fb, zb, pb, btn, view, proj,
                           0.20f, 0.12f, 0.20f, e -> color, 1, rcfg, stats);

        } else if (e -> type == ENT_NPC) {

            Mat4    body = m4_translate(e -> pos.x, e -> pos.y + 0.72f, e -> pos.z);
            Mat4    head = m4_translate(e -> pos.x, e -> pos.y + 1.38f, e -> pos.z);

            draw_local_box(fb, zb, pb, body, view, proj,
                           0.32f, 0.48f, 0.32f, PACK_RGB(165, 55, 65), 0, rcfg, stats);
            draw_local_box(fb, zb, pb, head, view, proj,
                           0.22f, 0.18f, 0.22f, PACK_RGB(255, 95, 75), 1, rcfg, stats);

        } else if (e -> type == ENT_PROJECTILE) {

            Mat4    tm = m4_translate(e -> pos.x, e -> pos.y, e -> pos.z);

            draw_octahedron(fb, zb, pb, tm, view, proj,
                            e -> radius, e -> color, 1, rcfg, stats);

        }

    }

    {

        const Texture  *tex_ptrs[WORLD_MAX_TEX];

        for (i = 0; i < w -> tex_count && i < WORLD_MAX_TEX; ++i) {

            tex_ptrs[i] = &w -> textures[i].tex;

        }

        phys_render(&w -> phys,
                    fb,
                    zb,
                    pb,
                    tex_ptrs,
                    w -> tex_count,
                    all_lights,
                    total_lights,
                    w -> cfg.fog_color,
                    view,
                    proj,
                    &frustum,
                    rcfg,
                    stats);

    }

}
