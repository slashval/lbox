#include    "types.h"
#include    "platform.h"
#include    "math3d.h"
#include    "draw.h"
#include    "raster.h"
#include    <math.h>
#include    <stdio.h>
#include    <stdlib.h>
#include    <string.h>

static const Vec3 g_cube_verts[8] = {

    { -1.0f, -1.0f, -1.0f },
    {  1.0f, -1.0f, -1.0f },
    {  1.0f,  1.0f, -1.0f },
    { -1.0f,  1.0f, -1.0f },
    { -1.0f, -1.0f,  1.0f },
    {  1.0f, -1.0f,  1.0f },
    {  1.0f,  1.0f,  1.0f },
    { -1.0f,  1.0f,  1.0f }

};

static const int g_cube_tris[12][3] = {

    { 0, 2, 1 }, { 0, 3, 2 },
    { 5, 7, 4 }, { 5, 6, 7 },
    { 4, 3, 0 }, { 4, 7, 3 },
    { 1, 6, 5 }, { 1, 2, 6 },
    { 3, 6, 2 }, { 3, 7, 6 },
    { 4, 1, 5 }, { 4, 0, 1 }

};

int main(int argc, char *argv[]) {

    Framebuffer     fb;
    ZBuffer         zb;
    InputState      input;
    Vec3            cam_pos;
    float           cam_yaw;
    float           angle;
    u32             last_ticks;
    u32             fps_timer;
    u32             frames;

    (void)argc;
    (void)argv;

    fb.width  = FB_WIDTH;
    fb.height = FB_HEIGHT;
    fb.pixels = (u32 *)malloc((size_t)(fb.width * fb.height) * sizeof(u32));

    if (!fb.pixels) {

        fprintf(stderr, "OUT OF MEMORY ALLOCATING FRAME BUFFER...\n");

        return 1;

    }

    if (!zb_init(&zb, fb.width, fb.height)) {

        fprintf(stderr, "OUT OF MEMORY ALLOCATING Z-BUFFER...\n");
        free(fb.pixels);

        return 1;

    }

    if (!plat_init("PSHOT-ENG -- CH 03 RASTERIZER", fb.width, fb.height, WIN_SCALE)) {

        zb_free(&zb);
        free(fb.pixels);

        return 1;

    }

    memset(&input, 0, sizeof(input));

    cam_pos     = v3_make(0.0f, 0.0f, -4.5f);
    cam_yaw     = 0.0f;
    angle       = 0.0f;
    last_ticks  = plat_get_ticks();
    fps_timer   = last_ticks;
    frames      = 0;

    while (!input.quit) {

        u32     now;
        u32     dt_ms;
        float   dt;
        float   speed;
        float   sin_y;
        float   cos_y;
        Mat4    model;
        Mat4    view;
        Mat4    proj;
        int     i;

        now        = plat_get_ticks();
        dt_ms      = now - last_ticks;
        last_ticks = now;
        dt         = (float)dt_ms * 0.001f;

        if (dt > 0.1f) { dt = 0.1f; }

        plat_poll_input(&input);

        if (input.keys[KEY_LEFT])  { cam_yaw -= 1.8f * dt; }
        if (input.keys[KEY_RIGHT]) { cam_yaw += 1.8f * dt; }

        speed = 3.5f * dt;
        sin_y = (float)sin((double)cam_yaw);
        cos_y = (float)cos((double)cam_yaw);

        if (input.keys[KEY_W]) {

            cam_pos.x += sin_y * speed;
            cam_pos.z += cos_y * speed;

        }

        if (input.keys[KEY_S]) {

            cam_pos.x -= sin_y * speed;
            cam_pos.z -= cos_y * speed;

        }

        if (input.keys[KEY_A]) {

            cam_pos.x -= cos_y * speed;
            cam_pos.z += sin_y * speed;

        }

        if (input.keys[KEY_D]) {

            cam_pos.x += cos_y * speed;
            cam_pos.z -= sin_y * speed;

        }

        angle += 1.1f * dt;

        model = m4_mul(m4_rot_y(angle), m4_rot_x(angle * 0.6f));
        view  = m4_view_fps(cam_pos, cam_yaw, 0.0f);
        proj  = m4_perspective(70.0f,
                               (float)fb.width / (float)fb.height,
                               0.1f,
                               100.0f);

        fb_clear(&fb, PACK_RGB(14, 16, 24));
        zb_clear(&zb);

        for (i = 0; i < 12; ++i) {

            Vec3    v0;
            Vec3    v1;
            Vec3    v2;

            v0 = g_cube_verts[g_cube_tris[i][0]];
            v1 = g_cube_verts[g_cube_tris[i][1]];
            v2 = g_cube_verts[g_cube_tris[i][2]];

            rast_tri_flat(&fb,
                          &zb,
                          model,
                          view,
                          proj,
                          v0,
                          v1,
                          v2,
                          PACK_RGB(170, 120, 90));

        }

        plat_present(&fb);

        ++frames;

        if (now - fps_timer >= 1000u) {

            printf("FPS: %u\n", frames);

            frames    = 0;
            fps_timer = now;

        }

    }

    plat_shutdown();
    zb_free(&zb);
    free(fb.pixels);

    return 0;

}