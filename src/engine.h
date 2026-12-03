#ifndef     ENGINE_H
#define     ENGINE_H

#include    "types.h"
#include    "pkg.h"
#include    "world.h"
#include    "raster.h"
#include    "shader.h"

#define     ENG_MAX_PKGS        32
#define     ENG_HIST_LEN        40
#define     ENG_CONSOLE_LINES   10
#define     ENG_CONSOLE_LEN     96

typedef struct Engine Engine;

typedef struct {

    void    (*on_init)(Engine *eng, void *userdata);
    void    (*on_update)(Engine *eng, float dt, void *userdata);
    void    (*on_render)(Engine *eng, void *userdata);
    void    (*on_hud)(Engine *eng, void *userdata);
    void    (*on_shutdown)(Engine *eng, void *userdata);
    void     *userdata;

} LboxGameHooks;

struct Engine {

    Framebuffer     fb;
    ZBuffer         zb;
    PostBuffer      pb;
    InputState      input;
    PkgArchive      pkg;
    World           world;
    Player          player;
    PkgInfo         packages[ENG_MAX_PKGS];
    int             pkg_count;
    int             pkg_selected;
    int             pkg_scroll;
    int             standalone_mode;
    char            active_pkg_path[256];
    char            status_msg[96];
    float           status_timer;
    float           sens_mult;
    int             invert_y;
    int             smooth_mouse;
    u32             render_flags;
    u32             fps;
    float           frame_ms;
    float           update_ms;
    float           render_ms;
    float           post_ms;
    float           game_time;
    RastStats       rast_stats;
    float           frame_hist[ENG_HIST_LEN];
    int             frame_hist_idx;
    int             dev_overlay_mode;
    int             dev_minimap;
    int             dev_wireframe;
    int             dev_debug_view;
    int             dev_fps_uncap;
    int             console_open;
    char            console_buf[ENG_CONSOLE_LEN];
    int             console_len;
    char            console_log[ENG_CONSOLE_LINES][ENG_CONSOLE_LEN];
    int             console_log_count;

};

int     engine_init(Engine *eng);
void    engine_shutdown(Engine *eng);
void    engine_run(Engine *eng, const char *initial_pkg);
void    engine_run_embedded(Engine *eng,
                            const u8 *pkg_data,
                            u32 pkg_size,
                            const LboxGameHooks *hooks);
void    engine_run_app(Engine *eng, const LboxGameHooks *hooks);

#endif
