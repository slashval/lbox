#ifndef     PHYSICS_H
#define     PHYSICS_H

#include    "types.h"
#include    "math3d.h"
#include    "tex.h"
#include    "shader.h"
#include    "raster.h"

#define     PHYS_MAX_BODIES     64
#define     PHYS_MAX_STATIC     256
#define     PHYS_MAX_JOINTS     32
#define     PHYS_MAX_CONTACTS   256

typedef enum {

    PHYS_SHAPE_BOX = 0,
    PHYS_SHAPE_SPHERE

} PhysShapeType;

typedef struct {

    int     type;
    AABB3   bounds;
    int     ramp_dir;
    int     solid;

} PhysStaticCol;

typedef struct {

    int             active;
    PhysShapeType   shape;
    Vec3            pos;
    Vec3            vel;
    Quat            orient;
    Vec3            ang_vel;
    Vec3            force;
    Vec3            torque;
    Vec3            half_extents;
    float           radius;
    float           mass;
    float           inv_mass;
    Vec3            inv_inertia_local;
    Mat3            inv_inertia_world;
    float           restitution;
    float           friction;
    float           linear_damping;
    float           angular_damping;
    int             sleeping;
    float           sleep_timer;
    int             is_kinematic;
    int             grabbed;
    int             tex_id;
    u32             color;
    ShaderType      shader;
    AABB3           aabb;

} PhysBody;

typedef struct {

    int     active;
    int     body_a;
    int     body_b;
    Vec3    local_a;
    Vec3    local_b;
    float   rest_len;
    float   stiffness;
    float   damping;

} PhysJoint;

typedef struct {

    int     body_a;
    int     body_b;
    Vec3    point;
    Vec3    normal;
    float   depth;

} PhysContact;

typedef struct {

    PhysBody        bodies[PHYS_MAX_BODIES];
    int             body_count;
    PhysStaticCol   statics[PHYS_MAX_STATIC];
    int             static_count;
    PhysJoint       joints[PHYS_MAX_JOINTS];
    int             joint_count;
    Vec3            gravity;
    float           slop;
    float           baumgarte;
    int             iterations;
    int             substeps;
    int             active_contacts;

} PhysWorld;

void    phys_init(PhysWorld *pw);
void    phys_clear_bodies(PhysWorld *pw);
void    phys_clear_statics(PhysWorld *pw);
int     phys_add_static(PhysWorld *pw,
                        int type,
                        AABB3 bounds,
                        int ramp_dir,
                        int solid);
void    phys_update_static(PhysWorld *pw,
                           int idx,
                           AABB3 bounds,
                           int solid);
int     phys_add_box(PhysWorld *pw,
                     Vec3 pos,
                     Vec3 half_extents,
                     float mass,
                     int tex_id,
                     u32 color);
int     phys_add_sphere(PhysWorld *pw,
                        Vec3 pos,
                        float radius,
                        float mass,
                        int tex_id,
                        u32 color);
int     phys_add_joint(PhysWorld *pw,
                       int body_a,
                       int body_b,
                       Vec3 local_a,
                       Vec3 local_b,
                       float rest_len,
                       float stiffness,
                       float damping);
void    phys_wake(PhysBody *b);
void    phys_apply_force(PhysBody *b, Vec3 f);
void    phys_apply_impulse(PhysBody *b, Vec3 impulse);
void    phys_apply_impulse_at(PhysBody *b, Vec3 impulse, Vec3 world_point);
int     phys_raycast(const PhysWorld *pw,
                     Ray3 ray,
                     float max_t,
                     int *out_body,
                     float *out_t,
                     Vec3 *out_normal);
void    phys_step(PhysWorld *pw, float dt);
void    phys_interact_player(PhysWorld *pw,
                             Vec3 *p_pos,
                             Vec3 *p_vel,
                             float p_rad,
                             float p_height,
                             int *out_on_ground,
                             float dt);
void    phys_render(const PhysWorld *pw,
                    Framebuffer *fb,
                    ZBuffer *zb,
                    PostBuffer *pb,
                    const Texture * const *textures,
                    int tex_count,
                    const DynLight *lights,
                    int light_count,
                    u32 fog_col,
                    Mat4 view,
                    Mat4 proj,
                    const Frustum *frustum,
                    const RastConfig *cfg,
                    RastStats *stats);

#endif
