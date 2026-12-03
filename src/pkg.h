#ifndef     PKG_H
#define     PKG_H

#include    "types.h"
#include    "math3d.h"

#define     PKG_MAGIC           "LBOXPK01"
#define     PKG_VERSION         1u
#define     PKG_NAME_MAX        48
#define     PKG_MAX_ENTRIES     128
#define     PKG_MAX_MAP_DIM     64

#define     PKG_TYPE_RAW        0u
#define     PKG_TYPE_CFG        1u
#define     PKG_TYPE_MAP        2u
#define     PKG_TYPE_BMP        3u
#define     PKG_TYPE_SRC        4u

typedef struct {

    char    name[PKG_NAME_MAX];
    u32     type;
    u32     size;
    u32     crc32;
    u8     *data;

} PkgEntry;

typedef struct {

    int         entry_count;
    PkgEntry   *entries;

} PkgArchive;

typedef struct {

    char    title[64];
    char    author[48];
    char    version[16];
    char    description[128];
    char    map_entry[PKG_NAME_MAX];
    char    wall_tex_1[64];
    char    wall_tex_2[64];
    char    wall_tex_3[64];
    char    floor_tex[64];
    char    ceil_tex[64];
    int     has_ceiling;
    int     has_skybox;
    int     render_modern;
    int     lightmap_res;
    u32     fog_color;
    u32     sky_color;
    u32     sky_top;
    u32     sky_horizon;
    u32     sun_color;
    u32     ambient_color;
    Vec3    sun_dir;
    float   bloom_intensity;
    float   fog_start;
    float   fog_end;
    float   cell_size;
    float   wall_height;
    float   fov;
    float   move_speed;
    float   sprint_speed;
    float   jump_vel;
    float   gravity;
    float   air_accel;
    float   air_cap;
    float   ground_accel;
    float   friction;
    float   player_radius;
    float   player_height;
    float   eye_height;
    float   step_height;
    float   mouse_sens;
    float   mouse_smooth;
    float   spawn_yaw;
    float   beep_jump_freq;
    int     beep_jump_ms;
    float   beep_land_freq;
    int     beep_land_ms;
    float   beep_pick_freq;
    int     beep_pick_ms;

} GameConfig;

typedef struct {

    char        path[256];
    char        filename[64];
    int         is_dir;
    int         entry_count;
    int         map_w;
    int         map_h;
    u8          preview[PKG_MAX_MAP_DIM * PKG_MAX_MAP_DIM];
    GameConfig  cfg;

} PkgInfo;

u32     pkg_crc32(const u8 *data, u32 size);
u32     pkg_guess_type(const char *name);

void    pkg_init(PkgArchive *pkg);
void    pkg_free(PkgArchive *pkg);

int     pkg_load(PkgArchive *pkg, const char *path);
int     pkg_load_mem(PkgArchive *pkg, const u8 *data, u32 size);
int     pkg_save(const PkgArchive *pkg, const char *path);
int     pkg_save_mem(const PkgArchive *pkg, u8 **out_buf, u32 *out_size);

const PkgEntry *pkg_find(const PkgArchive *pkg, const char *name);
int     pkg_set(PkgArchive *pkg,
                const char *name,
                u32 type,
                const void *data,
                u32 size);
int     pkg_set_file(PkgArchive *pkg,
                     const char *name,
                     const char *file_path);
int     pkg_remove(PkgArchive *pkg, const char *name);

void    pkg_cfg_defaults(GameConfig *cfg);
int     pkg_cfg_parse(GameConfig *cfg, const u8 *data, u32 size);
int     pkg_cfg_format(const GameConfig *cfg, char *buf, int buf_size);
int     pkg_cfg_set_key(PkgArchive *pkg, const char *key, const char *value);
int     pkg_cfg_get_key(const PkgArchive *pkg,
                        const char *key,
                        char *out,
                        int out_size);

int     pkg_pack_dir(const char *dir_path, const char *lpk_path);
int     pkg_unpack_dir(const char *lpk_path, const char *dir_path);
int     pkg_create_template(const char *target_path, const char *title);

int     pkg_probe(const char *path, PkgInfo *info);
int     pkg_scan_dir(const char *dir_path, PkgInfo *out, int max_count);
int     pkg_scan_default(PkgInfo *out, int max_count);

#endif
