#ifndef     RASTER_H
#define     RASTER_H

#include    "types.h"
#include    "math3d.h"
#include    "tex.h"
#include    "shader.h"

#define     RAST_DBG_NONE       0
#define     RAST_DBG_ZBUF       1
#define     RAST_DBG_LIGHTMAP   2
#define     RAST_DBG_NORMALS    3

typedef struct {

    Vec3    pos;
    float   u;
    float   v;

} Vertex;

typedef struct {

    Vec3    pos;
    float   u;
    float   v;
    float   lu;
    float   lv;
    float   ao;

} ShadedVert;

typedef struct {

    int     width;
    int     height;
    u32    *rgb;

} Lightmap;

typedef struct {

    int     width;
    int     height;
    float  *inv_z;

} ZBuffer;

typedef struct {

    float   fog_start;
    float   fog_end;
    u32     render_flags;
    int     wireframe;
    int     debug_mode;
    float   time_sec;
    Vec3    cam_pos;

} RastConfig;

typedef struct {

    u32     tris_submitted;
    u32     tris_frustum_culled;
    u32     tris_backface_culled;
    u32     tris_clipped;
    u32     tris_culled;
    u32     tris_drawn;
    u32     pixels_drawn;
    u32     light_evals;

} RastStats;

int     zb_init(ZBuffer *zb, int w, int h);
void    zb_free(ZBuffer *zb);
void    zb_clear(ZBuffer *zb);
void    zb_visualize(Framebuffer *fb, const ZBuffer *zb);

int     lm_init(Lightmap *lm, int w, int h);
void    lm_free(Lightmap *lm);
u32     lm_sample_bilinear(const Lightmap *lm, float lu, float lv);

void    rast_stats_reset(RastStats *stats);

void    rast_tri_flat(Framebuffer *fb,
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
                      RastStats *stats);

void    rast_tri_tex(Framebuffer *fb,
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
                     RastStats *stats);

void    rast_tri_shaded(Framebuffer *fb,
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
                        RastStats *stats);

#endif
