#ifndef     WORLD_H
#define     WORLD_H

#include    "types.h"
#include    "math3d.h"
#include    "raster.h"
#include    "tex.h"
#include    "shader.h"
#include    "physics.h"
#include    "pkg.h"

#define     WORLD_MAX_TEX       24
#define     WORLD_MAX_ENTITIES  128
#define     WORLD_MAX_LIGHTS    SHADER_MAX_LIGHTS
#define     WORLD_MAX_VARS      48
#define     WORLD_MAX_RULES     24

typedef enum {

    COL_BOX = 0,
    COL_RAMP

} ColliderType;

typedef enum {

    PHASE_PLAYING = 0,
    PHASE_PAUSED,
    PHASE_VICTORY,
    PHASE_GAMEOVER,
    PHASE_CUSTOM

} GamePhase;

typedef enum {

    ENT_NONE = 0,
    ENT_CRYSTAL,
    ENT_GOAL,
    ENT_PROP,
    ENT_MOVER,
    ENT_PICKUP,
    ENT_TRIGGER,
    ENT_BUTTON,
    ENT_DOOR,
    ENT_HAZARD,
    ENT_TELEPORTER,
    ENT_JUMPPAD,
    ENT_PROJECTILE,
    ENT_NPC,
    ENT_SPAWNER

} EntityType;

typedef enum {

    RULE_OP_EQ = 0,
    RULE_OP_NE,
    RULE_OP_GE,
    RULE_OP_LE,
    RULE_OP_GT,
    RULE_OP_LT

} RuleOp;

typedef enum {

    RULE_ACT_FIRE = 0,
    RULE_ACT_SET,
    RULE_ACT_ADD,
    RULE_ACT_PHASE,
    RULE_ACT_MSG

} RuleAction;

typedef enum {

    WORLD_SFX_NONE = 0,
    WORLD_SFX_PICKUP,
    WORLD_SFX_GOAL,
    WORLD_SFX_JUMPPAD,
    WORLD_SFX_TELEPORT,
    WORLD_SFX_SWITCH,
    WORLD_SFX_SHOOT,
    WORLD_SFX_HURT,
    WORLD_SFX_KILL,
    WORLD_SFX_GRAB

} WorldSfxEvent;

typedef struct {

    ColliderType    type;
    AABB3           bounds;
    int             ramp_dir;
    int             solid;

} WorldCollider;

typedef struct {

    Vec3        v[4];
    float       u[4];
    float       vt[4];
    float       ao[4];
    int         is_tri;
    Vec3        normal;
    Vec3        tangent;
    Vec3        bitangent;
    Vec3        center;
    AABB3       bounds;
    int         tex_id;
    Material    mat;
    Lightmap    lm;
    int         cast_shadow;
    int         is_dynamic;

} WorldSurface;

typedef struct {

    AABB3   bounds;
    int     left;
    int     right;
    int     first;
    int     count;

} WorldBvhNode;

typedef struct {

    char        name[32];
    Texture     tex;
    ShaderType  default_shader;
    u32         tint;

} WorldTexSlot;

typedef struct {

    char    name[24];
    int     value;
    int     initial_value;
    int     tracked;

} GameVar;

typedef struct {

    int         active;
    int         triggered;
    int         once;
    char        var_name[24];
    RuleOp      op;
    int         cmp_val;
    RuleAction  action;
    char        arg1[32];
    int         arg2;

} WorldRule;

typedef struct {

    EntityType  type;
    char        id[24];
    char        target[24];
    char        var_name[24];
    Vec3        pos;
    Vec3        base_pos;
    Vec3        size;
    Vec3        move_delta;
    Vec3        dest;
    Vec3        vel;
    float       speed;
    float       radius;
    float       cooldown;
    float       timer;
    float       respawn_time;
    u32         color;
    int         active;
    int         state;
    int         amount;
    int         hp;
    int         max_hp;
    int         once;
    int         owner;
    int         col_idx;
    int         surf_start;
    int         surf_count;
    int         light_idx;
    int         tex_id;

} WorldEntity;

typedef struct {

    Vec3    pos;
    Vec3    vel;
    float   yaw;
    float   pitch;
    float   smooth_dx;
    float   smooth_dy;
    float   walk_bob;
    float   bob_amp;
    float   eye_offset;
    float   jump_buffer;
    float   coyote_timer;
    float   shoot_cooldown;
    float   hurt_timer;
    float   held_dist;
    int     held_body;
    int     crouched;
    int     on_ground;
    int     noclip;
    int     god_mode;
    int     flashlight;
    int     ground_entity;

} Player;

typedef struct {

    int             loaded;
    GamePhase       phase;
    AABB3           bounds;
    float           spawn_x;
    float           spawn_y;
    float           spawn_z;
    float           spawn_yaw;
    int             items_total;
    int             items_collected;
    int             goal_reached;
    GameConfig      cfg;
    WorldTexSlot    textures[WORLD_MAX_TEX];
    int             tex_count;
    WorldSurface   *surfs;
    int             surf_count;
    int             surf_cap;
    WorldCollider  *colliders;
    int             col_count;
    int             col_cap;
    WorldBvhNode   *bvh_nodes;
    int            *bvh_indices;
    int             bvh_count;
    DynLight        lights[WORLD_MAX_LIGHTS];
    float           light_base_int[WORLD_MAX_LIGHTS];
    int             light_count;
    WorldEntity     entities[WORLD_MAX_ENTITIES];
    int             entity_count;
    GameVar         vars[WORLD_MAX_VARS];
    int             var_count;
    WorldRule       rules[WORLD_MAX_RULES];
    int             rule_count;
    PhysWorld       phys;
    char            event_msg[64];

} World;

void    world_init(World *w);
void    world_free(World *w);
int     world_load_from_pkg(World *w,
                            const PkgArchive *pkg,
                            char *err_buf,
                            int err_len);

int     world_register_tex(World *w,
                           const PkgArchive *pkg,
                           const char *name,
                           const char *spec,
                           ShaderType shader,
                           u32 tint);
int     world_find_tex(const World *w, const char *name_or_id);

int     world_add_quad(World *w,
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
                       int cast_shadow);
int     world_add_tri(World *w,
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
                      int cast_shadow);
int     world_add_box(World *w,
                      Vec3 bmin,
                      Vec3 bmax,
                      int tex_id,
                      float us,
                      float vs,
                      int add_collider);
int     world_add_ramp(World *w,
                       Vec3 bmin,
                       Vec3 bmax,
                       int ramp_dir,
                       int tex_id,
                       float us,
                       float vs);
int     world_add_stairs(World *w,
                         Vec3 bmin,
                         Vec3 bmax,
                         int steps,
                         int ramp_dir,
                         int tex_id);
int     world_add_pillar(World *w,
                         Vec3 base_center,
                         float radius,
                         float height,
                         int sides,
                         int tex_id);
int     world_add_light(World *w,
                        Vec3 pos,
                        float r,
                        float g,
                        float b,
                        float radius,
                        float intensity,
                        int style);
int     world_add_entity(World *w,
                         EntityType type,
                         Vec3 pos,
                         float radius,
                         u32 color);

void    world_set_var(World *w, const char *name, int value);
void    world_add_var(World *w, const char *name, int delta);
int     world_get_var(const World *w, const char *name, int default_val);
void    world_track_var(World *w, const char *name, int tracked);
void    world_fire_event(World *w, Player *p, const char *target_id);

void    world_bake(World *w);
void    world_reset_entities(World *w);
void    world_update(World *w, float time_sec, float dt);
int     world_step_gameplay(World *w,
                            Player *p,
                            const InputState *in,
                            float dt,
                            char *out_msg,
                            int msg_len);
int     world_update_items(World *w, const Player *p);
int     world_raycast(const World *w,
                      Ray3 ray,
                      float max_t,
                      float *out_t,
                      Vec3 *out_normal);

void    player_init(Player *p, const World *w);
void    player_update(Player *p,
                      World *w,
                      const InputState *in,
                      float dt,
                      float sens_mult,
                      int invert_y,
                      int smooth_mouse);
Vec3    player_eye_pos(const Player *p);

void    world_render(const World *w,
                     Framebuffer *fb,
                     ZBuffer *zb,
                     PostBuffer *pb,
                     const Player *player,
                     Mat4 view,
                     Mat4 proj,
                     float time_sec,
                     const RastConfig *rcfg,
                     RastStats *stats);

#endif
