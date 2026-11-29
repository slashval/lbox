#ifndef     RASTER_H
#define     RASTER_H

#include    "types.h"
#include    "math3d.h"

typedef struct {

    Vec3    pos;
    float   u;
    float   v;

} Vertex;

typedef struct {

    int     width;
    int     height;
    float  *inv_z;

} ZBuffer;

int     zb_init(ZBuffer *zb, int w, int h);
void    zb_free(ZBuffer *zb);
void    zb_clear(ZBuffer *zb);

void    rast_tri_flat(Framebuffer *fb,
                      ZBuffer *zb,
                      Mat4 model,
                      Mat4 view,
                      Mat4 proj,
                      Vec3 v0,
                      Vec3 v1,
                      Vec3 v2,
                      u32  base_color);

#endif