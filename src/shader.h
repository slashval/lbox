#ifndef     SHADER_H
#define     SHADER_H

#include    "types.h"
#include    "math3d.h"
#include    "tex.h"

#define     SHADER_MAX_LIGHTS   32
#define     SHADER_MAX_CUSTOM   8

#define     RENDER_FLAG_LIGHTMAP   (1u << 0)
#define     RENDER_FLAG_NORMALMAP  (1u << 1)
#define     RENDER_FLAG_SPECULAR   (1u << 2)
#define     RENDER_FLAG_BILINEAR   (1u << 3)
#define     RENDER_FLAG_BLOOM      (1u << 4)
#define     RENDER_FLAG_SSAO       (1u << 5)
#define     RENDER_FLAG_EDGEAA     (1u << 6)
#define     RENDER_FLAG_VIGNETTE   (1u << 7)
#define     RENDER_FLAG_DITHER     (1u << 8)
#define     RENDER_FLAG_SKYBOX     (1u << 9)

#define     RENDER_FLAGS_MODERN    (RENDER_FLAG_LIGHTMAP  | \
                                    RENDER_FLAG_NORMALMAP | \
                                    RENDER_FLAG_SPECULAR  | \
                                    RENDER_FLAG_BLOOM     | \
                                    RENDER_FLAG_SSAO      | \
                                    RENDER_FLAG_VIGNETTE  | \
                                    RENDER_FLAG_SKYBOX)

#define     RENDER_FLAGS_LEGACY    (RENDER_FLAG_LIGHTMAP)

typedef enum {

    SHADER_STANDARD = 0,
    SHADER_EMISSIVE,
    SHADER_WATER,
    SHADER_HOLOGRAM,
    SHADER_METAL_GLOSS,
    SHADER_CUSTOM_0,
    SHADER_CUSTOM_1,
    SHADER_CUSTOM_2,
    SHADER_CUSTOM_3

} ShaderType;

typedef struct {

    ShaderType      type;
    float           spec_strength;
    float           spec_power;
    float           emissive;
    float           uv_scale_u;
    float           uv_scale_v;
    u32             tint;

} Material;

typedef struct {

    Vec3    pos;
    float   r;
    float   g;
    float   b;
    float   radius;
    float   intensity;
    int     style;
    int     active;
    int     is_spot;
    Vec3    dir;
    float   cos_cone;

} DynLight;

typedef struct {

    Vec3    world_pos;
    Vec3    normal;
    Vec3    tangent;
    Vec3    bitangent;
    Vec3    cam_pos;
    float   u;
    float   v;
    float   depth;
    float   time_sec;
    u32     albedo;
    u32     lightmap_rgb;
    float   ao;
    u8      spec_mask;
    s8      ts_nx;
    s8      ts_ny;
    s8      ts_nz;

} ShaderFragIn;

typedef u32 (*LboxShaderFn)(const ShaderFragIn *in,
                            const Material *mat,
                            const DynLight *lights,
                            int light_count,
                            void *userdata);

typedef struct {

    int     width;
    int     height;
    int     bw;
    int     bh;
    u32    *bloom_a;
    u32    *bloom_b;
    u32    *scratch;
    u8     *glow_mask;

} PostBuffer;

void        shader_init_registry(void);
int         shader_register(int slot, LboxShaderFn fn, void *userdata);
Material    shader_default_material(ShaderType type);

u32         shader_eval_fragment(const ShaderFragIn *in,
                                 const Material *mat,
                                 const DynLight *lights,
                                 int light_count,
                                 u32 render_flags);

int         post_init(PostBuffer *pb, int w, int h);
void        post_free(PostBuffer *pb);
void        post_clear_glow(PostBuffer *pb);
void        post_apply(Framebuffer *fb,
                       const float *inv_z,
                       PostBuffer *pb,
                       u32 render_flags,
                       float bloom_intensity);

void        shader_render_skybox(Framebuffer *fb,
                                 const float *inv_z,
                                 float yaw,
                                 float pitch,
                                 float fov_deg,
                                 Vec3 sun_dir,
                                 u32 sky_top,
                                 u32 sky_horizon);

#endif
