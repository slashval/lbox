#ifndef     TEX_H
#define     TEX_H

#include    "types.h"

typedef struct {

    int     width;
    int     height;
    int     pot_w;
    int     pot_h;
    u32    *pixels;
    s8     *normals;
    u8     *spec_map;

} Texture;

int     tex_make_brick(Texture *tex, int size);
int     tex_make_checker(Texture *tex, int size, u32 c0, u32 c1);
int     tex_make_stone(Texture *tex, int size, u32 base_col);
int     tex_make_metal(Texture *tex, int size, u32 base_col);
int     tex_make_wood(Texture *tex, int size, u32 base_col);
int     tex_make_tech(Texture *tex, int size, u32 base_col, u32 accent_col);
int     tex_make_water(Texture *tex, int size, u32 base_col);
int     tex_load_bmp24(Texture *tex, const char *path);
int     tex_load_bmp24_mem(Texture *tex, const u8 *data, u32 size);
void    tex_build_maps(Texture *tex, float bump_strength, float spec_bias);
void    tex_free(Texture *tex);

u32     tex_sample_nearest(const Texture *tex, float u, float v);
u32     tex_sample_bilinear(const Texture *tex, float u, float v);

#endif
