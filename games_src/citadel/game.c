#include    "lbox.h"
#include    <stdio.h>

static void citadel_hud(Engine *eng, void *userdata) {

    char    buf[48];

    LBOX_UNUSED(userdata);

    if (!eng) { return; }

    sprintf(buf, "CORES:%d/%d  LGT:%s",
            eng -> world.items_collected,
            eng -> world.items_total,
            eng -> player.flashlight ? "ON" : "OFF");

    fb_rect_dim(&eng -> fb, 4, 20, 128, 13, 2);
    fb_text(&eng -> fb, 8, 23, buf, PACK_RGB(120, 230, 255));

}

static const LboxGameHooks g_citadel_hooks = {

    NULL,
    NULL,
    NULL,
    citadel_hud,
    NULL,
    NULL

};

const LboxGameHooks *lbox_game_hooks(void) {

    return &g_citadel_hooks;

}
