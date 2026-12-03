#include    "engine.h"
#include    "platform.h"
#include    "draw.h"
#include    "audio.h"
#include    "math3d.h"
#include    <math.h>
#include    <stdio.h>
#include    <stdlib.h>
#include    <string.h>

typedef enum {

    ENG_ACT_NONE = 0,
    ENG_ACT_RESUME,
    ENG_ACT_RESTART,
    ENG_ACT_MENU,
    ENG_ACT_QUIT

} PauseAction;

static void str_copy_e(char *dst, int dst_size, const char *src) {

    int     i;

    if (!dst || dst_size <= 0) { return; }

    if (!src) {

        dst[0] = '\0';

        return;

    }

    for (i = 0; i + 1 < dst_size && src[i] != '\0'; ++i) { dst[i] = src[i]; }

    dst[i] = '\0';

}

static void str_trunc(char *dst, int dst_size, const char *src, int max_chars) {

    int     i;

    if (!dst || dst_size <= 0) { return; }

    if (!src) {

        dst[0] = '\0';

        return;

    }

    for (i = 0; i + 1 < dst_size && i < max_chars && src[i] != '\0'; ++i) {

        dst[i] = src[i];

    }

    dst[i] = '\0';

}

static void set_status(Engine *eng, const char *msg, float secs) {

    str_copy_e(eng -> status_msg, sizeof(eng -> status_msg), msg);
    eng -> status_timer = secs;

}

static int point_in_rect(int px, int py, int x, int y, int w, int h) {

    return px >= x && px < (x + w) && py >= y && py < (y + h);

}

static void draw_crosshair(Framebuffer *fb, u32 color) {

    int     cx;
    int     cy;

    cx = fb -> width  / 2;
    cy = fb -> height / 2;

    fb_line(fb, cx - 7, cy, cx - 2, cy, color);
    fb_line(fb, cx + 2, cy, cx + 7, cy, color);
    fb_line(fb, cx, cy - 7, cx, cy - 2, color);
    fb_line(fb, cx, cy + 2, cx, cy + 7, color);
    fb_pixel(fb, cx, cy, color);

}

static void draw_wrapped_text(Framebuffer *fb,
                              int x,
                              int y,
                              int max_cols,
                              int max_lines,
                              const char *text,
                              u32 color) {

    int     line;
    int     pos;

    if (!text) { return; }

    line = 0;
    pos  = 0;

    while (text[pos] != '\0' && line < max_lines) {

        char    row[64];
        int     len;
        int     split;

        while (text[pos] == ' ') { ++pos; }

        if (text[pos] == '\0') { break; }

        len   = 0;
        split = -1;

        while (text[pos + len] != '\0' && len < max_cols && len < 62) {

            if (text[pos + len] == ' ') { split = len; }

            ++len;

        }

        if (text[pos + len] != '\0' && split > 0) { len = split; }

        memcpy(row, text + pos, (size_t)len);
        row[len] = '\0';

        fb_text(fb, x, y + (line * 9), row, color);

        pos += len;
        ++line;

    }

}

static void draw_menu_preview_map(Framebuffer *fb,
                                  const PkgInfo *info,
                                  int bx,
                                  int by,
                                  int bw,
                                  int bh) {

    int     mw;
    int     mh;
    int     cell;
    int     ox;
    int     oy;
    int     gz;
    int     gx;

    fb_rect(fb, bx, by, bw, bh, PACK_RGB(12, 16, 22));
    fb_rect_outline(fb, bx, by, bw, bh, PACK_RGB(55, 72, 94));

    if (!info || info -> map_w <= 0 || info -> map_h <= 0) {

        fb_text(fb, bx + 12, by + (bh / 2) - 4, "NO MAP DATA", PACK_RGB(120, 130, 145));

        return;

    }

    mw   = info -> map_w;
    mh   = info -> map_h;
    cell = (bw - 8) / mw;

    if (((bh - 8) / mh) < cell) { cell = (bh - 8) / mh; }
    if (cell < 1) { cell = 1; }

    ox = bx + ((bw - (mw * cell)) / 2);
    oy = by + ((bh - (mh * cell)) / 2);

    for (gz = 0; gz < mh; ++gz) {

        for (gx = 0; gx < mw; ++gx) {

            u8      t = info -> preview[(gz * PKG_MAX_MAP_DIM) + gx];
            u32     col;

            if (t == 0) { continue; }

            col = (t == 1) ? PACK_RGB(170, 96, 72)  :
                  (t == 2) ? PACK_RGB(104, 132, 160) :
                  (t == 3) ? PACK_RGB(150, 146, 138) :
                  (t == 4) ? PACK_RGB(80, 235, 110)  :
                  (t == 5) ? PACK_RGB(80, 225, 255)  :
                             PACK_RGB(255, 200, 60);

            fb_rect(fb,
                    ox + (gx * cell),
                    oy + (gz * cell),
                    cell > 1 ? cell - 1 : 1,
                    cell > 1 ? cell - 1 : 1,
                    col);

        }

    }

}

static void render_startup_menu(const Engine *eng,
                                int hover_btn,
                                const char *err_msg) {

    Framebuffer    *fb;
    int             list_x;
    int             list_y;
    int             list_w;
    int             list_h;
    int             row_h;
    int             vis_rows;
    int             i;
    char            hdr[64];

    fb = (Framebuffer *)&eng -> fb;

    fb_clear(fb, PACK_RGB(14, 18, 26));
    fb_rect(fb, 0, 0, fb -> width, 48, PACK_RGB(22, 30, 44));
    fb_line(fb, 0, 48, fb -> width - 1, 48, PACK_RGB(70, 120, 180));

    fb_text_scaled(fb, 16, 12, 3, "LBOX ENGINE", PACK_RGB(240, 245, 255));

#if LBOX_DEV
    fb_rect(fb, 488, 12, 136, 24, PACK_RGB(48, 86, 44));
    fb_rect_outline(fb, 488, 12, 136, 24, PACK_RGB(110, 230, 120));
    fb_text_scaled(fb, 496, 17, 2, "DEV BUILD", PACK_RGB(180, 255, 190));
#else
    fb_rect(fb, 488, 12, 136, 24, PACK_RGB(38, 56, 84));
    fb_rect_outline(fb, 488, 12, 136, 24, PACK_RGB(100, 150, 210));
    fb_text_scaled(fb, 496, 17, 2, "PKG RUNNER", PACK_RGB(200, 225, 255));
#endif

    sprintf(hdr, "PACKAGES DETECTED: %d", eng -> pkg_count);
    fb_text_scaled(fb, 16, 58, 1, hdr, PACK_RGB(160, 185, 215));
    fb_text_scaled(fb, 356, 58, 1, "PACKAGE INSPECTOR & MAP PREVIEW", PACK_RGB(130, 150, 175));

    list_x   = 16;
    list_y   = 76;
    list_w   = 324;
    list_h   = 328;
    row_h    = 25;
    vis_rows = 12;

    fb_rect(fb, list_x, list_y, list_w, list_h, PACK_RGB(18, 24, 34));
    fb_rect_outline(fb, list_x, list_y, list_w, list_h, PACK_RGB(55, 72, 94));

    if (eng -> pkg_count == 0) {

        fb_text(fb, list_x + 14, list_y + 24,  "NO PACKAGES FOUND",       PACK_RGB(240, 140, 120));
        fb_text(fb, list_x + 14, list_y + 44,  "SCAN PATHS:",             PACK_RGB(160, 175, 195));
        fb_text(fb, list_x + 14, list_y + 60,  "  ./packages/*.lpk",      PACK_RGB(210, 220, 235));
        fb_text(fb, list_x + 14, list_y + 74,  "  ./games/*.lpk",         PACK_RGB(210, 220, 235));
        fb_text(fb, list_x + 14, list_y + 98,  "CREATE WITH:",            PACK_RGB(160, 175, 195));
        fb_text(fb, list_x + 14, list_y + 114, "./lbox-pkg new",          PACK_RGB(130, 220, 170));
        fb_text(fb, list_x + 14, list_y + 128, " packages/demo.lpk",      PACK_RGB(130, 220, 170));

    } else {

        for (i = 0; i < vis_rows; ++i) {

            int             idx = eng -> pkg_scroll + i;
            int             ry  = list_y + 6 + (i * row_h);
            const PkgInfo  *pi;
            char            label[48];
            char            short_title[36];
            int             sel;

            if (idx >= eng -> pkg_count) { break; }

            pi  = &eng -> packages[idx];
            sel = (idx == eng -> pkg_selected);

            if (sel) {

                fb_rect(fb, list_x + 4, ry, list_w - 8, row_h - 3, PACK_RGB(42, 74, 118));
                fb_rect_outline(fb,
                                list_x + 4,
                                ry,
                                list_w - 8,
                                row_h - 3,
                                PACK_RGB(110, 185, 255));

            }

            str_trunc(short_title, sizeof(short_title), pi -> cfg.title, 32);
            sprintf(label, "%s %s", pi -> is_dir ? "[DIR]" : "[LPK]", short_title);

            fb_text(fb,
                    list_x + 12,
                    ry + 7,
                    label,
                    sel ? PACK_RGB(255, 255, 255) : PACK_RGB(190, 200, 215));

        }

    }

    {

        int             rx = 356;
        int             ry = 76;
        int             rw = 268;
        int             rh = 328;
        const PkgInfo  *cur;

        fb_rect(fb, rx, ry, rw, rh, PACK_RGB(18, 24, 34));
        fb_rect_outline(fb, rx, ry, rw, rh, PACK_RGB(55, 72, 94));

        if (eng -> pkg_count > 0 &&
            eng -> pkg_selected >= 0 &&
            eng -> pkg_selected < eng -> pkg_count) {

            char    line[64];
            char    short_s[40];

            cur = &eng -> packages[eng -> pkg_selected];

            str_trunc(short_s, sizeof(short_s), cur -> cfg.title, 20);
            fb_text_scaled(fb, rx + 12, ry + 12, 2, short_s, PACK_RGB(255, 230, 140));

            str_trunc(short_s, sizeof(short_s), cur -> filename, 38);
            fb_text(fb, rx + 12, ry + 34, short_s, PACK_RGB(140, 185, 230));

            str_trunc(short_s, sizeof(short_s), cur -> cfg.author, 24);
            sprintf(line, "BY: %s   V%s", short_s, cur -> cfg.version);
            fb_text(fb, rx + 12, ry + 48, line, PACK_RGB(165, 175, 190));

            sprintf(line, "LUMPS:%d  MODE:%s  LM:%d",
                    cur -> entry_count,
                    cur -> cfg.render_modern ? "MODERN" : "LEGACY",
                    cur -> cfg.lightmap_res);
            fb_text(fb, rx + 12, ry + 62, line, PACK_RGB(165, 175, 190));

            draw_wrapped_text(fb,
                              rx + 12,
                              ry + 82,
                              40,
                              6,
                              cur -> cfg.description,
                              PACK_RGB(195, 205, 220));

            draw_menu_preview_map(fb, cur, rx + 12, ry + 150, rw - 24, 166);

        } else {

            fb_text(fb, rx + 72, ry + 152, "NO SELECTION", PACK_RGB(120, 130, 145));

        }

    }

    if (err_msg && err_msg[0] != '\0') {

        fb_text(fb, 16, 409, err_msg, PACK_RGB(255, 110, 100));

    }

    {

        int     b1_col = (hover_btn == 1) ? PACK_RGB(60, 130, 80) : PACK_RGB(40, 92, 56);
        int     b2_col = (hover_btn == 2) ? PACK_RGB(65, 95, 140) : PACK_RGB(42, 64, 96);
        int     b3_col = (hover_btn == 3) ? PACK_RGB(130, 58, 58) : PACK_RGB(88, 42, 42);

        fb_rect(fb, 16, 424, 196, 38, b1_col);
        fb_rect_outline(fb, 16, 424, 196, 38, PACK_RGB(120, 230, 150));
        fb_text_scaled(fb, 44, 435, 2, "ENTER: PLAY", PACK_RGB(240, 255, 245));

        fb_rect(fb, 222, 424, 196, 38, b2_col);
        fb_rect_outline(fb, 222, 424, 196, 38, PACK_RGB(130, 180, 240));
        fb_text_scaled(fb, 254, 435, 2, "R: RESCAN", PACK_RGB(230, 240, 255));

        fb_rect(fb, 428, 424, 196, 38, b3_col);
        fb_rect_outline(fb, 428, 424, 196, 38, PACK_RGB(230, 120, 120));
        fb_text_scaled(fb, 464, 435, 2, "ESC: QUIT", PACK_RGB(255, 230, 230));

    }

}

static int run_startup_menu(Engine *eng,
                            char *chosen_path,
                            int chosen_size,
                            const char *init_err) {

    char    err_msg[96];
    int     hover_btn;

    plat_set_mouse_grab(0);

#if LBOX_DEV
    plat_set_title("LBOX ENGINE [DEV] -- SELECT GAME PACKAGE");
#else
    plat_set_title("LBOX RUNTIME -- SELECT GAME PACKAGE");
#endif

    eng -> pkg_count    = pkg_scan_default(eng -> packages, ENG_MAX_PKGS);
    eng -> pkg_selected = 0;
    eng -> pkg_scroll   = 0;
    str_copy_e(err_msg, sizeof(err_msg), init_err ? init_err : "");

    while (!eng -> input.quit) {

        int     launch;
        int     i;

        plat_poll_input(&eng -> input);

        launch    = 0;
        hover_btn = 0;

        if (point_in_rect(eng -> input.mouse_x, eng -> input.mouse_y, 16, 424, 196, 38)) {

            hover_btn = 1;

        } else if (point_in_rect(eng -> input.mouse_x, eng -> input.mouse_y, 222, 424, 196, 38)) {

            hover_btn = 2;

        } else if (point_in_rect(eng -> input.mouse_x, eng -> input.mouse_y, 428, 424, 196, 38)) {

            hover_btn = 3;

        }

        if (eng -> input.pressed[KEY_ESC] || eng -> input.pressed[KEY_Q]) {

            return 0;

        }

        if (eng -> input.pressed[KEY_R] ||
            ((eng -> input.mouse_clicked & MOUSE_BTN_LEFT) && hover_btn == 2)) {

            eng -> pkg_count    = pkg_scan_default(eng -> packages, ENG_MAX_PKGS);
            eng -> pkg_selected = 0;
            eng -> pkg_scroll   = 0;
            err_msg[0]          = '\0';

        }

        if ((eng -> input.mouse_clicked & MOUSE_BTN_LEFT) && hover_btn == 3) { return 0; }

        if (eng -> pkg_count > 0) {

            if (eng -> input.pressed[KEY_DOWN] ||
                eng -> input.pressed[KEY_S] ||
                eng -> input.mouse_wheel < 0) {

                ++eng -> pkg_selected;

                if (eng -> pkg_selected >= eng -> pkg_count) {

                    eng -> pkg_selected = eng -> pkg_count - 1;

                }

                if (eng -> pkg_selected >= eng -> pkg_scroll + 12) {

                    eng -> pkg_scroll = eng -> pkg_selected - 11;

                }

            }

            if (eng -> input.pressed[KEY_UP] ||
                eng -> input.pressed[KEY_W] ||
                eng -> input.mouse_wheel > 0) {

                --eng -> pkg_selected;

                if (eng -> pkg_selected < 0) { eng -> pkg_selected = 0; }

                if (eng -> pkg_selected < eng -> pkg_scroll) {

                    eng -> pkg_scroll = eng -> pkg_selected;

                }

            }

            if (eng -> input.mouse_clicked & MOUSE_BTN_LEFT) {

                for (i = 0; i < 12; ++i) {

                    int     idx = eng -> pkg_scroll + i;
                    int     ry  = 82 + (i * 25);

                    if (idx >= eng -> pkg_count) { break; }

                    if (point_in_rect(eng -> input.mouse_x,
                                      eng -> input.mouse_y,
                                      20,
                                      ry,
                                      316,
                                      22)) {

                        if (eng -> pkg_selected == idx) {

                            launch = 1;

                        } else {

                            eng -> pkg_selected = idx;

                        }

                        break;

                    }

                }

                if (hover_btn == 1) { launch = 1; }

            }

            if (eng -> input.pressed[KEY_ENTER] || eng -> input.pressed[KEY_SPACE]) {

                launch = 1;

            }

            if (launch) {

                str_copy_e(chosen_path,
                           chosen_size,
                           eng -> packages[eng -> pkg_selected].path);

                return 1;

            }

        }

        render_startup_menu(eng, hover_btn, err_msg);
        plat_present(&eng -> fb);
        plat_delay(16);

    }

    return 0;

}

static void render_scene_frame(Engine *eng, int apply_post, int dbg_mode) {

    Mat4        view;
    Mat4        proj;
    RastConfig  rcfg;
    Vec3        eye;

    eye  = player_eye_pos(&eng -> player);
    view = m4_view_fps(eye, eng -> player.yaw, eng -> player.pitch);
    proj = m4_perspective(eng -> world.cfg.fov,
                          (float)eng -> fb.width / (float)eng -> fb.height,
                          0.1f,
                          120.0f);

    rcfg.fog_start  = eng -> world.cfg.fog_start;
    rcfg.fog_end    = eng -> world.cfg.fog_end;
    rcfg.render_flags = eng -> render_flags;
    rcfg.wireframe    = eng -> dev_wireframe;
    rcfg.debug_mode   = dbg_mode;
    rcfg.time_sec     = eng -> game_time;
    rcfg.cam_pos      = eye;

    zb_clear(&eng -> zb);
    post_clear_glow(&eng -> pb);

    if (!eng -> world.cfg.has_skybox ||
        (eng -> render_flags & RENDER_FLAG_SKYBOX) == 0u ||
        dbg_mode != RAST_DBG_NONE) {

        fb_clear(&eng -> fb,
                 eng -> world.cfg.has_ceiling
                 ? eng -> world.cfg.fog_color
                 : eng -> world.cfg.sky_color);

    }

    world_render(&eng -> world,
                 &eng -> fb,
                 &eng -> zb,
                 &eng -> pb,
                 &eng -> player,
                 view,
                 proj,
                 eng -> game_time,
                 &rcfg,
                 &eng -> rast_stats);

    if (eng -> world.cfg.has_skybox &&
        (eng -> render_flags & RENDER_FLAG_SKYBOX) != 0u &&
        dbg_mode == RAST_DBG_NONE) {

        shader_render_skybox(&eng -> fb,
                             eng -> zb.inv_z,
                             eng -> player.yaw,
                             eng -> player.pitch,
                             eng -> world.cfg.fov,
                             eng -> world.cfg.sun_dir,
                             eng -> world.cfg.sky_top,
                             eng -> world.cfg.sky_horizon);

    }

    if (dbg_mode == RAST_DBG_ZBUF) {

        zb_visualize(&eng -> fb, &eng -> zb);

    } else if (apply_post && dbg_mode == RAST_DBG_NONE) {

        post_apply(&eng -> fb,
                   eng -> zb.inv_z,
                   &eng -> pb,
                   eng -> render_flags,
                   eng -> world.cfg.bloom_intensity);

    }

}

static PauseAction run_pause_menu(Engine *eng) {

    int     sel;
    int     bx;
    int     by;
    int     bw;
    int     bh;
    int     num_opts;
    int     i;

    sel      = 0;
    num_opts = eng -> standalone_mode ? 6 : 7;
    bw       = 360;
    bh       = 64 + (num_opts * 32);
    bx       = (eng -> fb.width  - bw) / 2;
    by       = (eng -> fb.height - bh) / 2;

    plat_set_mouse_grab(0);

    while (!eng -> input.quit) {

        int     activate;

        plat_poll_input(&eng -> input);

        activate = 0;

        if (eng -> input.pressed[KEY_ESC]) {

            plat_set_mouse_grab(1);

            return ENG_ACT_RESUME;

        }

        if (eng -> input.pressed[KEY_DOWN] || eng -> input.pressed[KEY_S]) {

            sel = (sel + 1) % num_opts;

        }

        if (eng -> input.pressed[KEY_UP] || eng -> input.pressed[KEY_W]) {

            sel = (sel + num_opts - 1) % num_opts;

        }

        if (eng -> input.pressed[KEY_LEFT] || eng -> input.pressed[KEY_A]) {

            if (sel == 2) {

                eng -> sens_mult -= 0.1f;

                if (eng -> sens_mult < 0.2f) { eng -> sens_mult = 0.2f; }

            } else if (sel == 3) {

                eng -> invert_y = !eng -> invert_y;

            } else if (sel == 4) {

                eng -> render_flags = (eng -> render_flags == RENDER_FLAGS_MODERN)
                                      ? RENDER_FLAGS_LEGACY
                                      : RENDER_FLAGS_MODERN;

            }

        }

        if (eng -> input.pressed[KEY_RIGHT] || eng -> input.pressed[KEY_D]) {

            if (sel == 2) {

                eng -> sens_mult += 0.1f;

                if (eng -> sens_mult > 3.0f) { eng -> sens_mult = 3.0f; }

            } else if (sel == 3) {

                eng -> invert_y = !eng -> invert_y;

            } else if (sel == 4) {

                eng -> render_flags = (eng -> render_flags == RENDER_FLAGS_MODERN)
                                      ? RENDER_FLAGS_LEGACY
                                      : RENDER_FLAGS_MODERN;

            }

        }

        for (i = 0; i < num_opts; ++i) {

            int     ry = by + 48 + (i * 32);

            if (point_in_rect(eng -> input.mouse_x,
                              eng -> input.mouse_y,
                              bx + 18,
                              ry,
                              bw - 36,
                              26)) {

                sel = i;

                if (eng -> input.mouse_clicked & MOUSE_BTN_LEFT) { activate = 1; }

            }

        }

        if (eng -> input.pressed[KEY_ENTER] || eng -> input.pressed[KEY_SPACE]) {

            activate = 1;

        }

        if (activate) {

            if (sel == 0) {

                plat_set_mouse_grab(1);

                return ENG_ACT_RESUME;

            } else if (sel == 1) {

                plat_set_mouse_grab(1);

                return ENG_ACT_RESTART;

            } else if (sel == 2) {

                eng -> sens_mult += 0.2f;

                if (eng -> sens_mult > 3.0f) { eng -> sens_mult = 0.2f; }

            } else if (sel == 3) {

                eng -> invert_y = !eng -> invert_y;

            } else if (sel == 4) {

                eng -> render_flags = (eng -> render_flags == RENDER_FLAGS_MODERN)
                                      ? RENDER_FLAGS_LEGACY
                                      : RENDER_FLAGS_MODERN;

            } else if (!eng -> standalone_mode && sel == 5) {

                return ENG_ACT_MENU;

            } else {

                return ENG_ACT_QUIT;

            }

        }

        {

            char    opts[7][36];

            render_scene_frame(eng, 1, RAST_DBG_NONE);
            fb_rect_dim(&eng -> fb, 0, 0, eng -> fb.width, eng -> fb.height, 1);
            fb_rect(&eng -> fb, bx, by, bw, bh, PACK_RGB(20, 26, 36));
            fb_rect_outline(&eng -> fb, bx, by, bw, bh, PACK_RGB(95, 145, 210));
            fb_text_scaled(&eng -> fb, bx + 114, by + 16, 2, "GAME PAUSED", PACK_RGB(255, 235, 150));

            str_copy_e(opts[0], sizeof(opts[0]), "RESUME GAME");
            str_copy_e(opts[1], sizeof(opts[1]), "RESTART LEVEL");
            sprintf(opts[2], "MOUSE SENS: %.1fx", (double)eng -> sens_mult);
            sprintf(opts[3], "INVERT Y: %s", eng -> invert_y ? "ON" : "OFF");
            sprintf(opts[4], "SHADERS: %s",
                    (eng -> render_flags & RENDER_FLAG_BLOOM) ? "MODERN" : "LEGACY");

            if (eng -> standalone_mode) {

                str_copy_e(opts[5], sizeof(opts[5]), "QUIT GAME");

            } else {

                str_copy_e(opts[5], sizeof(opts[5]), "GAME SELECT MENU");
                str_copy_e(opts[6], sizeof(opts[6]), "QUIT ENGINE");

            }

            for (i = 0; i < num_opts; ++i) {

                int     ry = by + 48 + (i * 32);

                if (i == sel) {

                    fb_rect(&eng -> fb, bx + 18, ry, bw - 36, 26, PACK_RGB(48, 84, 132));
                    fb_rect_outline(&eng -> fb,
                                    bx + 18,
                                    ry,
                                    bw - 36,
                                    26,
                                    PACK_RGB(130, 195, 255));

                }

                fb_text(&eng -> fb,
                        bx + 32,
                        ry + 9,
                        opts[i],
                        (i == sel) ? PACK_RGB(255, 255, 255) : PACK_RGB(190, 200, 215));

            }

            plat_present(&eng -> fb);
            plat_delay(16);

        }

    }

    return ENG_ACT_QUIT;

}

#if LBOX_DEV

static void draw_dev_minimap(const Engine *eng, int bx, int by, int size) {

    Framebuffer    *fb;
    const World    *w;
    float           span_x;
    float           span_z;
    float           span;
    int             i;
    int             px;
    int             py;
    int             lx;
    int             ly;

    fb = (Framebuffer *)&eng -> fb;
    w  = &eng -> world;

    fb_rect_dim(fb, bx, by, size, size, 2);
    fb_rect_outline(fb, bx, by, size, size, PACK_RGB(90, 140, 190));

    if (!w -> loaded) { return; }

    span_x = w -> bounds.max.x - w -> bounds.min.x;
    span_z = w -> bounds.max.z - w -> bounds.min.z;
    span   = (span_x > span_z) ? span_x : span_z;

    if (span < 1.0f) { span = 1.0f; }

    for (i = 0; i < w -> col_count; ++i) {

        const WorldCollider *c = &w -> colliders[i];
        int                  x0;
        int                  y0;
        int                  x1;
        int                  y1;
        u32                  col;

        if (!c -> solid) { continue; }

        if ((c -> bounds.max.x - c -> bounds.min.x) > span * 0.7f &&
            (c -> bounds.max.z - c -> bounds.min.z) > span * 0.7f) {

            continue;

        }

        x0 = bx + 3 + (int)(((c -> bounds.min.x - w -> bounds.min.x) / span) * (float)(size - 6));
        y0 = by + 3 + (int)(((c -> bounds.min.z - w -> bounds.min.z) / span) * (float)(size - 6));
        x1 = bx + 3 + (int)(((c -> bounds.max.x - w -> bounds.min.x) / span) * (float)(size - 6));
        y1 = by + 3 + (int)(((c -> bounds.max.z - w -> bounds.min.z) / span) * (float)(size - 6));

        col = (c -> type == COL_RAMP) ? PACK_RGB(100, 165, 220) : PACK_RGB(155, 105, 85);

        fb_rect(fb, x0, y0, (x1 > x0) ? (x1 - x0) : 1, (y1 > y0) ? (y1 - y0) : 1, col);

    }

    for (i = 0; i < w -> entity_count; ++i) {

        const WorldEntity *e = &w -> entities[i];
        int                ex;
        int                ey;
        u32                ecol;

        if (!e -> active) { continue; }

        if (e -> type == ENT_CRYSTAL)       { ecol = PACK_RGB(80, 230, 255); }
        else if (e -> type == ENT_GOAL)     { ecol = PACK_RGB(255, 205, 60); }
        else if (e -> type == ENT_NPC)      { ecol = PACK_RGB(255, 65, 65); }
        else if (e -> type == ENT_JUMPPAD)  { ecol = PACK_RGB(40, 240, 220); }
        else if (e -> type == ENT_PICKUP)   { ecol = PACK_RGB(100, 250, 120); }
        else                                { continue; }

        ex = bx + 3 + (int)(((e -> pos.x - w -> bounds.min.x) / span) * (float)(size - 6));
        ey = by + 3 + (int)(((e -> pos.z - w -> bounds.min.z) / span) * (float)(size - 6));

        fb_rect(fb, ex - 1, ey - 1, 3, 3, ecol);

    }

    for (i = 0; i < w -> phys.body_count; ++i) {

        const PhysBody *b = &w -> phys.bodies[i];
        int             pxb;
        int             pyb;

        if (!b -> active) { continue; }

        pxb = bx + 3 + (int)(((b -> pos.x - w -> bounds.min.x) / span) * (float)(size - 6));
        pyb = by + 3 + (int)(((b -> pos.z - w -> bounds.min.z) / span) * (float)(size - 6));

        fb_rect(fb, pxb - 1, pyb - 1, 3, 3, PACK_RGB(255, 195, 90));

    }

    px = bx + 3 + (int)(((eng -> player.pos.x - w -> bounds.min.x) / span) * (float)(size - 6));
    py = by + 3 + (int)(((eng -> player.pos.z - w -> bounds.min.z) / span) * (float)(size - 6));
    lx = px + (int)(sin((double)eng -> player.yaw) * 10.0);
    ly = py + (int)(cos((double)eng -> player.yaw) * 10.0);

    fb_line(fb, px, py, lx, ly, PACK_RGB(255, 255, 120));
    fb_rect(fb, px - 2, py - 2, 4, 4, PACK_RGB(80, 255, 100));

}

static void console_push_line(Engine *eng, const char *txt) {

    int     i;

    if (!eng || !txt) { return; }

    if (eng -> console_log_count < ENG_CONSOLE_LINES) {

        str_copy_e(eng -> console_log[eng -> console_log_count++],
                   ENG_CONSOLE_LEN,
                   txt);

    } else {

        for (i = 0; i + 1 < ENG_CONSOLE_LINES; ++i) {

            str_copy_e(eng -> console_log[i], ENG_CONSOLE_LEN, eng -> console_log[i + 1]);

        }

        str_copy_e(eng -> console_log[ENG_CONSOLE_LINES - 1], ENG_CONSOLE_LEN, txt);

    }

}

static void console_exec(Engine *eng, const char *cmd) {

    char    verb[32];
    char    a1[32];
    char    a2[32];
    char    msg[128];
    int     n;

    if (!eng || !cmd || !cmd[0]) { return; }

    sprintf(msg, "] %.90s", cmd);
    console_push_line(eng, msg);

    a1[0] = '\0';
    a2[0] = '\0';
    n     = sscanf(cmd, "%31s %31s %31s", verb, a1, a2);

    if (n < 1) { return; }

    if (strcmp(verb, "help") == 0) {

        console_push_line(eng, "CMDS: vars set add spawn fire tp noclip god render phase clear");

    } else if (strcmp(verb, "clear") == 0) {

        eng -> console_log_count = 0;

    } else if (strcmp(verb, "vars") == 0) {

        int     i;

        for (i = 0; i < eng -> world.var_count && i < 6; ++i) {

            sprintf(msg, "  %s = %d%s",
                    eng -> world.vars[i].name,
                    eng -> world.vars[i].value,
                    eng -> world.vars[i].tracked ? " [HUD]" : "");
            console_push_line(eng, msg);

        }

    } else if (strcmp(verb, "set") == 0 && n >= 3) {

        int     v = atoi(a2);

        world_set_var(&eng -> world, a1, v);
        world_track_var(&eng -> world, a1, 1);
        sprintf(msg, "SET %s = %d", a1, v);
        console_push_line(eng, msg);

    } else if (strcmp(verb, "add") == 0 && n >= 3) {

        int     v = atoi(a2);

        world_add_var(&eng -> world, a1, v);
        sprintf(msg, "VAR %s = %d", a1, world_get_var(&eng -> world, a1, 0));
        console_push_line(eng, msg);

    } else if (strcmp(verb, "ents") == 0) {

        sprintf(msg, "ENTS:%d PHYS:%d CTC:%d SURF:%d",
                eng -> world.entity_count,
                eng -> world.phys.body_count,
                eng -> world.phys.active_contacts,
                eng -> world.surf_count);
        console_push_line(eng, msg);

    } else if (strcmp(verb, "spawn") == 0 && n >= 2) {

        float   cp  = (float)cos((double)eng -> player.pitch);
        float   sp  = (float)sin((double)eng -> player.pitch);
        float   sy  = (float)sin((double)eng -> player.yaw);
        float   cy  = (float)cos((double)eng -> player.yaw);
        Vec3    fwd = v3_norm(v3_make(sy * cp, sp, cy * cp));
        Vec3    pos = v3_add(player_eye_pos(&eng -> player), v3_scale(fwd, 2.8f));

        if (strcmp(a1, "sphere") == 0) {

            phys_add_sphere(&eng -> world.phys, pos, 0.42f, 5.0f, 0, PACK_RGB(160, 225, 255));
            console_push_line(eng, "SPAWNED SPHERE");

        } else if (strcmp(a1, "npc") == 0) {

            int     ni = world_add_entity(&eng -> world, ENT_NPC, pos, 0.48f, PACK_RGB(235, 70, 75));

            if (ni >= 0) {

                eng -> world.entities[ni].hp     = 40;
                eng -> world.entities[ni].max_hp = 40;
                eng -> world.entities[ni].speed  = 2.6f;

            }

            console_push_line(eng, "SPAWNED NPC");

        } else {

            phys_add_box(&eng -> world.phys, pos, v3_make(0.38f, 0.38f, 0.38f),
                         8.0f, 0, PACK_RGB(230, 195, 145));
            console_push_line(eng, "SPAWNED BOX");

        }

    } else if (strcmp(verb, "fire") == 0 && n >= 2) {

        world_fire_event(&eng -> world, &eng -> player, a1);
        sprintf(msg, "FIRED EVENT: %s", a1);
        console_push_line(eng, msg);

    } else if (strcmp(verb, "tp") == 0) {

        float   tx;
        float   ty;
        float   tz;

        if (sscanf(cmd, "%*s %f %f %f", &tx, &ty, &tz) == 3) {

            eng -> player.pos = v3_make(tx, ty, tz);
            eng -> player.vel = v3_make(0.0f, 0.0f, 0.0f);
            console_push_line(eng, "TELEPORTED");

        }

    } else if (strcmp(verb, "noclip") == 0 || strcmp(verb, "fly") == 0) {

        eng -> player.noclip = !eng -> player.noclip;
        console_push_line(eng, eng -> player.noclip ? "NOCLIP ON" : "NOCLIP OFF");

    } else if (strcmp(verb, "god") == 0) {

        eng -> player.god_mode = !eng -> player.god_mode;
        console_push_line(eng, eng -> player.god_mode ? "GOD MODE ON" : "GOD MODE OFF");

    } else if (strcmp(verb, "render") == 0 && n >= 2) {

        if (strcmp(a1, "legacy") == 0) { eng -> render_flags = RENDER_FLAGS_LEGACY; }
        else                           { eng -> render_flags = RENDER_FLAGS_MODERN; }

        console_push_line(eng,
                          (eng -> render_flags == RENDER_FLAGS_MODERN)
                          ? "RENDER: MODERN"
                          : "RENDER: LEGACY");

    } else if (strcmp(verb, "phase") == 0 && n >= 2) {

        if (strcmp(a1, "victory") == 0)       { eng -> world.phase = PHASE_VICTORY; }
        else if (strcmp(a1, "gameover") == 0) { eng -> world.phase = PHASE_GAMEOVER; }
        else                                  { eng -> world.phase = PHASE_PLAYING; }

        console_push_line(eng, "PHASE UPDATED");

    } else {

        console_push_line(eng, "UNKNOWN CMD - TYPE 'help'");

    }

}

static void draw_dev_console(const Engine *eng) {

    Framebuffer    *fb = (Framebuffer *)&eng -> fb;
    int             i;
    int             ch = 156;
    char            prompt[112];

    fb_rect_dim(fb, 0, 0, fb -> width, ch, 2);
    fb_line(fb, 0, ch, fb -> width - 1, ch, PACK_RGB(95, 165, 235));
    fb_text(fb, 10, 8, "LBOX DEV CONSOLE (~ CLOSE, TAB/ENTER EXEC)", PACK_RGB(140, 215, 255));

    for (i = 0; i < eng -> console_log_count; ++i) {

        fb_text(fb, 10, 24 + (i * 11), eng -> console_log[i], PACK_RGB(205, 215, 230));

    }

    fb_rect(fb, 8, ch - 20, fb -> width - 16, 15, PACK_RGB(18, 26, 38));
    fb_rect_outline(fb, 8, ch - 20, fb -> width - 16, 15, PACK_RGB(90, 145, 200));
    sprintf(prompt, "> %s_", eng -> console_buf);
    fb_text(fb, 14, ch - 16, prompt, PACK_RGB(255, 245, 175));

}

static void draw_dev_overlay(const Engine *eng) {

    Framebuffer    *fb;
    char            line[80];
    char            pkg_short[24];
    float           yaw_deg;
    float           pitch_deg;
    float           hspd;

    fb        = (Framebuffer *)&eng -> fb;
    yaw_deg   = eng -> player.yaw * (180.0f / PI);
    pitch_deg = eng -> player.pitch * (180.0f / PI);
    hspd      = (float)sqrt((double)((eng -> player.vel.x * eng -> player.vel.x) +
                                     (eng -> player.vel.z * eng -> player.vel.z)));

    {

        const char *p    = eng -> active_pkg_path;
        const char *last = p;

        while (*p) {

            if (*p == '/' || *p == '\\') { last = p + 1; }

            ++p;

        }

        str_trunc(pkg_short, sizeof(pkg_short), last, 16);

    }

    if (eng -> dev_overlay_mode == 2) {

        if (eng -> dev_minimap) {

            draw_dev_minimap(eng, fb -> width - 134, fb -> height - 156, 126);

        }

        return;

    }

    if (eng -> dev_overlay_mode == 1) {

        fb_rect_dim(fb, 0, 0, fb -> width, 18, 2);
        sprintf(line,
                "DEV:%s  %u FPS (%.1fms)  XYZ:%.1f,%.1f,%.1f  SPD:%.1f  DRW:%u  PHYS:%d %s",
                pkg_short,
                (unsigned int)eng -> fps,
                (double)eng -> frame_ms,
                (double)eng -> player.pos.x,
                (double)eng -> player.pos.y,
                (double)eng -> player.pos.z,
                (double)hspd,
                (unsigned int)eng -> rast_stats.tris_drawn,
                eng -> world.phys.body_count,
                eng -> player.noclip ? "FLY" : "");
        fb_text(fb, 8, 5, line, PACK_RGB(160, 255, 180));

        if (eng -> dev_minimap) {

            draw_dev_minimap(eng, fb -> width - 134, fb -> height - 156, 126);

        }

        return;

    }

    fb_rect_dim(fb, 6, 6, 316, 108, 2);
    fb_rect_outline(fb, 6, 6, 316, 108, PACK_RGB(60, 120, 80));

    sprintf(line, "DEV:%s  %u FPS (%.1fms) [%dx%d]",
            pkg_short,
            (unsigned int)eng -> fps,
            (double)eng -> frame_ms,
            fb -> width,
            fb -> height);
    fb_text(fb, 12, 11, line, PACK_RGB(150, 255, 170));

    sprintf(line, "UPD:%.1f  RND:%.1f  PST:%.1f  CAP:%s",
            (double)eng -> update_ms,
            (double)eng -> render_ms,
            (double)eng -> post_ms,
            eng -> dev_fps_uncap ? "UNC" : "60");
    fb_text(fb, 12, 23, line, PACK_RGB(205, 225, 240));

    sprintf(line, "POS: %.2f %.2f %.2f",
            (double)eng -> player.pos.x,
            (double)eng -> player.pos.y,
            (double)eng -> player.pos.z);
    fb_text(fb, 12, 35, line, PACK_RGB(220, 230, 245));

    sprintf(line, "VEL:%.1f,%.1f  SPD:%.1f  [%s]",
            (double)eng -> player.vel.x,
            (double)eng -> player.vel.z,
            (double)hspd,
            eng -> player.noclip   ? "FLY" :
            eng -> player.crouched ? "CRH" :
            eng -> player.on_ground ? "GND" : "AIR");
    fb_text(fb, 12, 47, line, PACK_RGB(220, 230, 245));

    sprintf(line, "YAW:%3.0f PIT:%+3.0f  FL:%d  SURF:%d",
            (double)yaw_deg,
            (double)pitch_deg,
            eng -> player.flashlight,
            eng -> world.surf_count);
    fb_text(fb, 12, 59, line, PACK_RGB(190, 215, 255));

    sprintf(line, "MS:%+d,%+d SENS:%.1fx RND:%s PHY:%d/%d",
            eng -> input.mouse_dx,
            eng -> input.mouse_dy,
            (double)eng -> sens_mult,
            (eng -> render_flags & RENDER_FLAG_NORMALMAP) ? "MOD" : "LEG",
            eng -> world.phys.body_count,
            eng -> world.phys.active_contacts);
    fb_text(fb, 12, 71, line, PACK_RGB(255, 220, 140));

    {

        int     i;
        int     sx = 12;
        int     sy = 104;

        for (i = 0; i < ENG_HIST_LEN; ++i) {

            int     idx = (eng -> frame_hist_idx + i) % ENG_HIST_LEN;
            int     h   = (int)(eng -> frame_hist[idx] * 0.75f);
            u32     col;

            if (h < 1)  { h = 1; }
            if (h > 18) { h = 18; }

            col = (eng -> frame_hist[idx] > 28.0f) ? PACK_RGB(255, 95, 80) :
                  (eng -> frame_hist[idx] > 17.0f) ? PACK_RGB(255, 210, 80) :
                                                     PACK_RGB(90, 235, 130);

            fb_rect(fb, sx + (i * 3), sy - h, 2, h, col);

        }

    }

    fb_rect_dim(fb, fb -> width - 224, 6, 218, 76, 2);
    fb_rect_outline(fb, fb -> width - 224, 6, 218, 76, PACK_RGB(60, 100, 145));

    sprintf(line, "FRS:%u  BFC:%u",
            (unsigned int)eng -> rast_stats.tris_frustum_culled,
            (unsigned int)eng -> rast_stats.tris_backface_culled);
    fb_text(fb, fb -> width - 216, 11, line, PACK_RGB(190, 220, 255));

    sprintf(line, "SUB:%u  DRW:%u",
            (unsigned int)eng -> rast_stats.tris_submitted,
            (unsigned int)eng -> rast_stats.tris_drawn);
    fb_text(fb, fb -> width - 216, 23, line, PACK_RGB(190, 220, 255));

    {

        float   overdraw = (float)eng -> rast_stats.pixels_drawn /
                           (float)(fb -> width * fb -> height);

        sprintf(line, "PX:%uk (%.2fx)",
                (unsigned int)(eng -> rast_stats.pixels_drawn / 1000u),
                (double)overdraw);
        fb_text(fb, fb -> width - 216, 35, line, PACK_RGB(255, 230, 150));

    }

    sprintf(line, "LGT:%d  LEVL:%uk",
            eng -> world.light_count,
            (unsigned int)(eng -> rast_stats.light_evals / 1000u));
    fb_text(fb, fb -> width - 216, 47, line, PACK_RGB(255, 200, 140));

    sprintf(line, "W:%d DBG:%d GEM:%d/%d PH:%d",
            eng -> dev_wireframe,
            eng -> dev_debug_view,
            eng -> world.items_collected,
            eng -> world.items_total,
            (int)eng -> world.phase);
    fb_text(fb, fb -> width - 216, 59, line, PACK_RGB(175, 240, 210));

    if (eng -> dev_minimap) {

        draw_dev_minimap(eng, fb -> width - 134, fb -> height - 156, 126);

    }

    fb_rect_dim(fb, 6, fb -> height - 20, fb -> width - 12, 15, 2);
    fb_text(fb,
            10,
            fb -> height - 16,
            "F1:HUD F2:MAP F3:WIR F4:DBG F5:RLD F6:FLY F9:RND F10:PP ~:CON E:USE LMB:FIRE RMB:GRAB",
            PACK_RGB(185, 205, 225));

}

#endif

static void draw_gameplay_hud(const Engine *eng) {

    Framebuffer    *fb = (Framebuffer *)&eng -> fb;
    char            line[96];
    int             hp;
    int             ammo;
    int             score;
    int             keys;
    int             hy;

    if (eng -> player.hurt_timer > 0.0f) {

        fb_rect_outline(fb, 0, 0, fb -> width, fb -> height, PACK_RGB(255, 45, 35));
        fb_rect_outline(fb, 2, 2, fb -> width - 4, fb -> height - 4, PACK_RGB(255, 70, 55));

    }

    hp    = world_get_var(&eng -> world, "health", 100);
    ammo  = world_get_var(&eng -> world, "ammo",   0);
    score = world_get_var(&eng -> world, "score",  0);
    keys  = world_get_var(&eng -> world, "keys",   0);

#if LBOX_DEV
    hy = fb -> height - 42;
#else
    hy = fb -> height - 26;
#endif

    fb_rect_dim(fb, 8, hy, 360, 18, 2);
    fb_rect_outline(fb, 8, hy, 360, 18, PACK_RGB(70, 110, 155));

    if (keys > 0 || eng -> world.items_total > 0) {

        sprintf(line, "HP:%d  AMMO:%d  SCORE:%d  KEYS:%d  GEMS:%d/%d",
                hp,
                ammo,
                score,
                keys,
                eng -> world.items_collected,
                eng -> world.items_total);

    } else {

        sprintf(line, "HP:%d  AMMO:%d  SCORE:%d", hp, ammo, score);

    }

    fb_text(fb, 14, hy + 5, line,
            (hp <= 30) ? PACK_RGB(255, 110, 100) : PACK_RGB(210, 235, 255));

    if (eng -> player.held_body >= 0) {

        fb_rect_dim(fb, (fb -> width / 2) - 70, hy - 22, 140, 16, 2);
        fb_text(fb,
                (fb -> width / 2) - 60,
                hy - 17,
                "GRAVITY HOLD [LMB:LAUNCH]",
                PACK_RGB(140, 240, 255));

    }

    if (eng -> world.phase == PHASE_VICTORY) {

        int     bw = 260;
        int     bh = 62;
        int     bx = (fb -> width - bw) / 2;
        int     by = 68;

        fb_rect_dim(fb, bx, by, bw, bh, 2);
        fb_rect_outline(fb, bx, by, bw, bh, PACK_RGB(255, 215, 80));
        fb_text_scaled(fb, bx + 26, by + 12, 2, "STAGE COMPLETE!", PACK_RGB(255, 235, 120));
        sprintf(line, "FINAL SCORE: %d   [ENTER: RESTART]", score);
        fb_text(fb, bx + 22, by + 40, line, PACK_RGB(220, 235, 250));

    } else if (eng -> world.phase == PHASE_GAMEOVER) {

        int     bw = 268;
        int     bh = 62;
        int     bx = (fb -> width - bw) / 2;
        int     by = 68;

        fb_rect_dim(fb, bx, by, bw, bh, 2);
        fb_rect_outline(fb, bx, by, bw, bh, PACK_RGB(255, 75, 70));
        fb_text_scaled(fb, bx + 54, by + 12, 2, "GAME OVER", PACK_RGB(255, 100, 90));
        fb_text(fb, bx + 36, by + 40, "[ENTER: RESTART LEVEL]", PACK_RGB(220, 230, 245));

    }

}

static int load_game_from_loaded_pkg(Engine *eng,
                                     const char *label,
                                     char *err,
                                     int err_len) {

    char    title_buf[128];

    if (!world_load_from_pkg(&eng -> world, &eng -> pkg, err, err_len)) {

        return 0;

    }

    str_copy_e(eng -> active_pkg_path, sizeof(eng -> active_pkg_path), label);
    player_init(&eng -> player, &eng -> world);

    eng -> game_time    = 0.0f;
    eng -> render_flags = eng -> world.cfg.render_modern
                          ? RENDER_FLAGS_MODERN
                          : RENDER_FLAGS_LEGACY;

#if LBOX_DEV
    sprintf(title_buf, "LBOX [DEV] -- %s", eng -> world.cfg.title);
#else
    sprintf(title_buf, "%s", eng -> world.cfg.title);
#endif

    plat_set_title(title_buf);

    return 1;

}

static int load_game_package(Engine *eng, const char *path, char *err, int err_len) {

    pkg_free(&eng -> pkg);
    pkg_init(&eng -> pkg);

    if (!pkg_load(&eng -> pkg, path)) {

        str_copy_e(err, err_len, "Failed to open package");

        return 0;

    }

    if (!load_game_from_loaded_pkg(eng, path, err, err_len)) {

        pkg_free(&eng -> pkg);

        return 0;

    }

    return 1;

}

static PauseAction run_game_loop(Engine *eng, const LboxGameHooks *hooks) {

    u32     last_ticks;
    u32     fps_timer;
    u32     frames;

    if (hooks && hooks -> on_init) { hooks -> on_init(eng, hooks -> userdata); }

    plat_set_mouse_grab(1);

    last_ticks = plat_get_ticks();
    fps_timer  = last_ticks;
    frames     = 0;

    while (!eng -> input.quit) {

        u32         now;
        u32         dt_ms;
        u32         t_upd0;
        u32         t_rnd0;
        u32         t_pst0;
        u32         t_end;
        float       dt;
        int         was_on_ground;
        int         picked;

        now   = plat_get_ticks();
        dt_ms = now - last_ticks;

        if (!eng -> dev_fps_uncap && dt_ms < 16u) {

            plat_delay(16u - dt_ms);
            now   = plat_get_ticks();
            dt_ms = now - last_ticks;

        } else if (dt_ms == 0u) {

            plat_delay(1u);
            now   = plat_get_ticks();
            dt_ms = now - last_ticks;

        }

        last_ticks = now;
        dt         = (float)dt_ms * 0.001f;

        if (dt > 0.05f)   { dt = 0.05f; }
        if (dt < 0.0005f) { dt = 0.0005f; }

        eng -> frame_ms = (float)dt_ms;
        eng -> frame_hist[eng -> frame_hist_idx] = eng -> frame_ms;
        eng -> frame_hist_idx = (eng -> frame_hist_idx + 1) % ENG_HIST_LEN;

        plat_poll_input(&eng -> input);

        if (eng -> input.quit) {

            if (hooks && hooks -> on_shutdown) { hooks -> on_shutdown(eng, hooks -> userdata); }

            return ENG_ACT_QUIT;

        }

        if (eng -> input.pressed[KEY_ESC]) {

#if LBOX_DEV
            if (eng -> console_open) {

                eng -> console_open = 0;
                plat_set_mouse_grab(1);
                last_ticks = plat_get_ticks();
                continue;

            }
#endif

            {

                PauseAction     act = run_pause_menu(eng);

                if (act == ENG_ACT_RESTART) {

                    char    err_r[64];

                    if (eng -> pkg.entry_count > 0 &&
                        load_game_from_loaded_pkg(eng, eng -> active_pkg_path, err_r, sizeof(err_r))) {

                        set_status(eng, "LEVEL RESTARTED", 1.5f);

                    } else {

                        world_reset_entities(&eng -> world);
                        player_init(&eng -> player, &eng -> world);
                        eng -> game_time = 0.0f;
                        set_status(eng, "LEVEL RESTARTED", 1.5f);

                    }

                } else if (act == ENG_ACT_MENU || act == ENG_ACT_QUIT) {

                    if (hooks && hooks -> on_shutdown) {

                        hooks -> on_shutdown(eng, hooks -> userdata);

                    }

                    return act;

                }

            }

            last_ticks = plat_get_ticks();
            continue;

        }

#if LBOX_DEV
        if (eng -> input.pressed[KEY_GRAVE]) {

            eng -> console_open = !eng -> console_open;
            plat_set_mouse_grab(!eng -> console_open);

        } else if (eng -> console_open) {

            int     k;

            for (k = 0; k < eng -> input.text_len; ++k) {

                char    ch = eng -> input.text_input[k];

                if (ch != '`' && ch != '~' &&
                    eng -> console_len + 1 < ENG_CONSOLE_LEN) {

                    eng -> console_buf[eng -> console_len++] = ch;
                    eng -> console_buf[eng -> console_len]   = '\0';

                }

            }

            if (eng -> input.repeated[KEY_BACKSPACE] && eng -> console_len > 0) {

                eng -> console_buf[--eng -> console_len] = '\0';

            }

            if (eng -> input.pressed[KEY_ENTER] || eng -> input.pressed[KEY_KP_ENTER]) {

                console_exec(eng, eng -> console_buf);
                eng -> console_len    = 0;
                eng -> console_buf[0] = '\0';

            }

        }
#endif

        if (eng -> input.pressed[KEY_LBRACKET]) {

            char    msg[48];

            eng -> sens_mult -= 0.1f;

            if (eng -> sens_mult < 0.2f) { eng -> sens_mult = 0.2f; }

            sprintf(msg, "SENSITIVITY: %.1fx", (double)eng -> sens_mult);
            set_status(eng, msg, 1.5f);

        }

        if (eng -> input.pressed[KEY_RBRACKET]) {

            char    msg[48];

            eng -> sens_mult += 0.1f;

            if (eng -> sens_mult > 3.0f) { eng -> sens_mult = 3.0f; }

            sprintf(msg, "SENSITIVITY: %.1fx", (double)eng -> sens_mult);
            set_status(eng, msg, 1.5f);

        }

#if LBOX_DEV

        if (eng -> input.pressed[KEY_F1]) {

            eng -> dev_overlay_mode = (eng -> dev_overlay_mode + 1) % 3;

        }

        if (eng -> input.pressed[KEY_F2]) {

            eng -> dev_minimap = !eng -> dev_minimap;

        }

        if (eng -> input.pressed[KEY_F3]) {

            eng -> dev_wireframe = !eng -> dev_wireframe;
            set_status(eng, eng -> dev_wireframe ? "WIREFRAME: ON" : "WIREFRAME: OFF", 1.2f);

        }

        if (eng -> input.pressed[KEY_F4]) {

            static const char *dbg_names[4] = {
                "DEBUG VIEW: OFF",
                "DEBUG VIEW: Z-BUFFER",
                "DEBUG VIEW: LIGHTMAPS",
                "DEBUG VIEW: NORMALS"
            };

            eng -> dev_debug_view = (eng -> dev_debug_view + 1) % 4;
            set_status(eng, dbg_names[eng -> dev_debug_view], 1.4f);

        }

        if (eng -> input.pressed[KEY_F5] && !eng -> standalone_mode) {

            char    err[64];
            Vec3    saved_pos   = eng -> player.pos;
            float   saved_yaw   = eng -> player.yaw;
            float   saved_pitch = eng -> player.pitch;

            if (load_game_package(eng, eng -> active_pkg_path, err, sizeof(err))) {

                eng -> player.pos   = saved_pos;
                eng -> player.yaw   = saved_yaw;
                eng -> player.pitch = saved_pitch;
                set_status(eng, "PACKAGE HOT-RELOADED!", 2.0f);

            } else {

                set_status(eng, err, 2.5f);

            }

        }

        if (eng -> input.pressed[KEY_F6]) {

            eng -> player.noclip = !eng -> player.noclip;
            set_status(eng, eng -> player.noclip ? "NOCLIP FLY: ON" : "NOCLIP FLY: OFF", 1.5f);

        }

        if (eng -> input.pressed[KEY_F7]) {

            eng -> smooth_mouse = !eng -> smooth_mouse;
            set_status(eng, eng -> smooth_mouse ? "MOUSE SMOOTH: ON" : "MOUSE SMOOTH: OFF", 1.5f);

        }

        if (eng -> input.pressed[KEY_F8]) {

            eng -> dev_fps_uncap = !eng -> dev_fps_uncap;
            set_status(eng, eng -> dev_fps_uncap ? "FPS CAP: UNLIMITED" : "FPS CAP: 60 FPS", 1.5f);

        }

        if (eng -> input.pressed[KEY_F9]) {

            eng -> render_flags = (eng -> render_flags == RENDER_FLAGS_MODERN)
                                  ? RENDER_FLAGS_LEGACY
                                  : RENDER_FLAGS_MODERN;
            set_status(eng,
                       (eng -> render_flags == RENDER_FLAGS_MODERN)
                       ? "SHADERS: MODERN"
                       : "SHADERS: LEGACY",
                       1.5f);

        }

        if (eng -> input.pressed[KEY_F10]) {

            u32     pp = RENDER_FLAG_BLOOM | RENDER_FLAG_SSAO | RENDER_FLAG_VIGNETTE;

            eng -> render_flags ^= pp;
            set_status(eng,
                       (eng -> render_flags & RENDER_FLAG_BLOOM)
                       ? "POST FX: ON"
                       : "POST FX: OFF",
                       1.5f);

        }

#endif

        t_upd0        = plat_get_ticks();
        was_on_ground = eng -> player.on_ground;

        if ((eng -> world.phase == PHASE_VICTORY || eng -> world.phase == PHASE_GAMEOVER) &&
            !eng -> console_open &&
            eng -> input.pressed[KEY_ENTER]) {

            char    err_r[64];

            if (eng -> pkg.entry_count > 0) {

                load_game_from_loaded_pkg(eng, eng -> active_pkg_path, err_r, sizeof(err_r));

            } else {

                world_reset_entities(&eng -> world);
                player_init(&eng -> player, &eng -> world);
                eng -> game_time = 0.0f;

            }

            set_status(eng, "LEVEL RESTARTED", 1.5f);

        }

        if (!eng -> console_open &&
            (eng -> world.phase == PHASE_PLAYING || eng -> world.phase == PHASE_CUSTOM)) {

            char    gmsg[64];

            player_update(&eng -> player,
                          &eng -> world,
                          &eng -> input,
                          dt,
                          eng -> sens_mult,
                          eng -> invert_y,
                          eng -> smooth_mouse);

            world_update(&eng -> world, eng -> game_time, dt);

            if (hooks && hooks -> on_update) {

                hooks -> on_update(eng, dt, hooks -> userdata);

            }

            if (was_on_ground && !eng -> player.on_ground && !eng -> player.noclip) {

                audio_play_sfx(AUDIO_WAVE_SINE,
                               eng -> world.cfg.beep_jump_freq,
                               eng -> world.cfg.beep_jump_freq * 1.4f,
                               eng -> world.cfg.beep_jump_ms,
                               0.65f);

            } else if (!was_on_ground && eng -> player.on_ground && !eng -> player.noclip) {

                audio_play_sfx(AUDIO_WAVE_NOISE,
                               eng -> world.cfg.beep_land_freq,
                               eng -> world.cfg.beep_land_freq * 0.7f,
                               eng -> world.cfg.beep_land_ms,
                               0.45f);

            }

            gmsg[0] = '\0';
            picked  = world_step_gameplay(&eng -> world,
                                          &eng -> player,
                                          &eng -> input,
                                          dt,
                                          gmsg,
                                          sizeof(gmsg));

            if (gmsg[0] != '\0') { set_status(eng, gmsg, 1.8f); }

            switch (picked) {

                case WORLD_SFX_PICKUP:

                    audio_play_sfx(AUDIO_WAVE_SQUARE,
                                   eng -> world.cfg.beep_pick_freq,
                                   eng -> world.cfg.beep_pick_freq * 1.5f,
                                   eng -> world.cfg.beep_pick_ms,
                                   0.55f);
                    break;

                case WORLD_SFX_GOAL:

                    audio_play_sfx(AUDIO_WAVE_SINE, 520.0f, 1040.0f, 180, 0.75f);
                    break;

                case WORLD_SFX_JUMPPAD:

                    audio_play_sfx(AUDIO_WAVE_SINE, 260.0f, 780.0f, 140, 0.75f);
                    break;

                case WORLD_SFX_TELEPORT:

                    audio_play_sfx(AUDIO_WAVE_SQUARE, 740.0f, 220.0f, 160, 0.65f);
                    break;

                case WORLD_SFX_SWITCH:

                    audio_play_sfx(AUDIO_WAVE_SQUARE, 380.0f, 540.0f, 80, 0.50f);
                    break;

                case WORLD_SFX_SHOOT:

                    audio_play_sfx(AUDIO_WAVE_SQUARE, 620.0f, 190.0f, 75, 0.55f);
                    break;

                case WORLD_SFX_HURT:

                    audio_play_sfx(AUDIO_WAVE_NOISE, 180.0f, 90.0f, 110, 0.65f);
                    break;

                case WORLD_SFX_KILL:

                    audio_play_sfx(AUDIO_WAVE_SQUARE, 440.0f, 880.0f, 110, 0.60f);
                    break;

                case WORLD_SFX_GRAB:

                    audio_play_sfx(AUDIO_WAVE_SINE, 300.0f, 420.0f, 55, 0.45f);
                    break;

                default:

                    break;

            }

            eng -> game_time += dt;

        }

        if (eng -> status_timer > 0.0f) {

            eng -> status_timer -= dt;

            if (eng -> status_timer < 0.0f) { eng -> status_timer = 0.0f; }

        }

        t_rnd0           = plat_get_ticks();
        eng -> update_ms = (float)(t_rnd0 - t_upd0);

        rast_stats_reset(&eng -> rast_stats);
        render_scene_frame(eng, 0, eng -> dev_debug_view);

        if (hooks && hooks -> on_render) { hooks -> on_render(eng, hooks -> userdata); }

        t_pst0           = plat_get_ticks();
        eng -> render_ms = (float)(t_pst0 - t_rnd0);

        if (eng -> dev_debug_view == RAST_DBG_NONE) {

            post_apply(&eng -> fb,
                       eng -> zb.inv_z,
                       &eng -> pb,
                       eng -> render_flags,
                       eng -> world.cfg.bloom_intensity);

        }

        t_end          = plat_get_ticks();
        eng -> post_ms = (float)(t_end - t_pst0);

        draw_crosshair(&eng -> fb, PACK_RGB(230, 235, 240));

        if (hooks && hooks -> on_hud) { hooks -> on_hud(eng, hooks -> userdata); }

#if LBOX_DEV
        draw_dev_overlay(eng);
        draw_gameplay_hud(eng);

        if (eng -> console_open) { draw_dev_console(eng); }
#else
        draw_gameplay_hud(eng);
#endif

        if (eng -> status_timer > 0.0f && eng -> status_msg[0] != '\0') {

            int     tw = (int)strlen(eng -> status_msg) * 6;
            int     tx = (eng -> fb.width - tw) / 2;
            int     sy = eng -> fb.height - 64;

            fb_rect_dim(&eng -> fb, tx - 8, sy, tw + 16, 16, 2);
            fb_text(&eng -> fb, tx, sy + 4, eng -> status_msg, PACK_RGB(255, 240, 140));

        }

        plat_present(&eng -> fb);
        ++frames;

        if (now - fps_timer >= 1000u) {

            eng -> fps = frames;
            frames     = 0;
            fps_timer  = now;

        }

    }

    if (hooks && hooks -> on_shutdown) { hooks -> on_shutdown(eng, hooks -> userdata); }

    return ENG_ACT_QUIT;

}

int engine_init(Engine *eng) {

    if (!eng) { return 0; }

    memset(eng, 0, sizeof(*eng));

    eng -> fb.width  = FB_WIDTH;
    eng -> fb.height = FB_HEIGHT;
    eng -> fb.pixels = (u32 *)malloc((size_t)(FB_WIDTH * FB_HEIGHT) * sizeof(u32));

    if (!eng -> fb.pixels) {

        fprintf(stderr, "OUT OF MEMORY ALLOCATING FRAME BUFFER\n");

        return 0;

    }

    if (!zb_init(&eng -> zb, FB_WIDTH, FB_HEIGHT)) {

        fprintf(stderr, "OUT OF MEMORY ALLOCATING Z-BUFFER\n");
        free(eng -> fb.pixels);
        eng -> fb.pixels = NULL;

        return 0;

    }

    if (!post_init(&eng -> pb, FB_WIDTH, FB_HEIGHT)) {

        zb_free(&eng -> zb);
        free(eng -> fb.pixels);
        eng -> fb.pixels = NULL;

        return 0;

    }

    if (!plat_init("LBOX ENGINE", FB_WIDTH, FB_HEIGHT, WIN_SCALE)) {

        post_free(&eng -> pb);
        zb_free(&eng -> zb);
        free(eng -> fb.pixels);
        eng -> fb.pixels = NULL;

        return 0;

    }

    shader_init_registry();
    audio_init();
    pkg_init(&eng -> pkg);
    world_init(&eng -> world);

    eng -> sens_mult        = 1.0f;
    eng -> invert_y         = 0;
    eng -> smooth_mouse     = 1;
    eng -> render_flags     = RENDER_FLAGS_MODERN;
    eng -> dev_overlay_mode = 0;
    eng -> dev_minimap      = 1;
    eng -> dev_wireframe    = 0;
    eng -> dev_debug_view   = RAST_DBG_NONE;
    eng -> dev_fps_uncap    = 0;

    return 1;

}

void engine_shutdown(Engine *eng) {

    if (!eng) { return; }

    world_free(&eng -> world);
    pkg_free(&eng -> pkg);
    audio_shutdown();
    plat_shutdown();
    post_free(&eng -> pb);
    zb_free(&eng -> zb);

    if (eng -> fb.pixels) {

        free(eng -> fb.pixels);
        eng -> fb.pixels = NULL;

    }

}

void engine_run(Engine *eng, const char *initial_pkg) {

    char    path_buf[256];
    char    err_buf[96];
    int     use_cli_pkg;

    if (!eng) { return; }

    eng -> standalone_mode = 0;
    use_cli_pkg            = (initial_pkg && initial_pkg[0] != '\0');
    err_buf[0]             = '\0';

    while (!eng -> input.quit) {

        PauseAction     act;

        if (use_cli_pkg) {

            str_copy_e(path_buf, sizeof(path_buf), initial_pkg);
            use_cli_pkg = 0;

        } else {

            if (!run_startup_menu(eng, path_buf, sizeof(path_buf), err_buf)) {

                break;

            }

        }

        err_buf[0] = '\0';

        if (!load_game_package(eng, path_buf, err_buf, sizeof(err_buf))) {

            fprintf(stderr, "Failed to load package %s: %s\n", path_buf, err_buf);

            continue;

        }

        act = run_game_loop(eng, NULL);

        if (act == ENG_ACT_QUIT) { break; }

    }

}

void engine_run_embedded(Engine *eng,
                         const u8 *pkg_data,
                         u32 pkg_size,
                         const LboxGameHooks *hooks) {

    char    err_buf[96];

    if (!eng || !pkg_data || pkg_size == 0u) { return; }

    eng -> standalone_mode = 1;
    pkg_free(&eng -> pkg);
    pkg_init(&eng -> pkg);

    if (!pkg_load_mem(&eng -> pkg, pkg_data, pkg_size)) {

        fprintf(stderr, "Failed to load embedded package\n");

        return;

    }

    if (!load_game_from_loaded_pkg(eng, "embedded.lpk", err_buf, sizeof(err_buf))) {

        fprintf(stderr, "Failed to load embedded world: %s\n", err_buf);

        return;

    }

    run_game_loop(eng, hooks);

}

void engine_run_app(Engine *eng, const LboxGameHooks *hooks) {

    if (!eng) { return; }

    eng -> standalone_mode = 1;
    player_init(&eng -> player, &eng -> world);
    eng -> game_time    = 0.0f;
    eng -> render_flags = eng -> world.cfg.render_modern
                          ? RENDER_FLAGS_MODERN
                          : RENDER_FLAGS_LEGACY;

    plat_set_title(eng -> world.cfg.title);
    run_game_loop(eng, hooks);

}
