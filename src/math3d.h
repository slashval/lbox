#ifndef     MATH3D_H
#define     MATH3D_H

#define     PI          3.14159265358979323846f
#define     DEG2RAD(d)  ((d) * (PI / 180.0f))

typedef struct {

    float   x;
    float   y;

} Vec2;

typedef struct {

    float   x;
    float   y;
    float   z;

} Vec3;

typedef struct {

    float   x;
    float   y;
    float   z;
    float   w;

} Vec4;

typedef struct {

    float   m[3][3];

} Mat3;

typedef struct {

    float   m[4][4];

} Mat4;

typedef struct {

    float   x;
    float   y;
    float   z;
    float   w;

} Quat;

typedef struct {

    Vec3    min;
    Vec3    max;

} AABB3;

typedef struct {

    Vec3    origin;
    Vec3    dir;

} Ray3;

typedef struct {

    Vec3    n;
    float   d;

} Plane3;

typedef struct {

    Plane3  planes[6];

} Frustum;

Vec2    v2_make(float x, float y);
Vec3    v3_make(float x, float y, float z);
Vec3    v3_add(Vec3 a, Vec3 b);
Vec3    v3_sub(Vec3 a, Vec3 b);
Vec3    v3_scale(Vec3 v, float s);
float   v3_dot(Vec3 a, Vec3 b);
Vec3    v3_cross(Vec3 a, Vec3 b);
float   v3_len(Vec3 v);
float   v3_len_sq(Vec3 v);
Vec3    v3_norm(Vec3 v);
Vec3    v3_lerp(Vec3 a, Vec3 b, float t);
Vec3    v3_min(Vec3 a, Vec3 b);
Vec3    v3_max(Vec3 a, Vec3 b);
Vec3    v3_clamp(Vec3 v, float min_v, float max_v);
Vec3    v3_clamp_len(Vec3 v, float max_len);
Vec3    v3_mul_comp(Vec3 a, Vec3 b);
Vec3    v3_abs(Vec3 v);
Vec3    v3_reflect(Vec3 v, Vec3 n);

Mat3    m3_identity(void);
Mat3    m3_mul(Mat3 a, Mat3 b);
Mat3    m3_transpose(Mat3 a);
Vec3    m3_mul_v3(Mat3 a, Vec3 v);

Quat    quat_identity(void);
Quat    quat_make(float x, float y, float z, float w);
Quat    quat_norm(Quat q);
Quat    quat_mul(Quat a, Quat b);
Quat    quat_from_axis_angle(Vec3 axis, float rad);
Quat    quat_from_euler(float yaw, float pitch, float roll);
Quat    quat_integrate(Quat q, Vec3 ang_vel, float dt);
Vec3    quat_rotate_vec(Quat q, Vec3 v);
void    quat_to_axes(Quat q, Vec3 *out_x, Vec3 *out_y, Vec3 *out_z);
Mat3    quat_to_mat3(Quat q);
Mat4    quat_to_mat4(Quat q, Vec3 pos);

Mat4    m4_identity(void);
Mat4    m4_mul(Mat4 a, Mat4 b);
Vec4    m4_mul_v4(Mat4 m, Vec4 v);
Vec3    m4_mul_point(Mat4 m, Vec3 p);
Vec3    m4_mul_dir(Mat4 m, Vec3 d);
Mat4    m4_translate(float tx, float ty, float tz);
Mat4    m4_rot_x(float rad);
Mat4    m4_rot_y(float rad);
Mat4    m4_rot_z(float rad);
Mat4    m4_perspective(float fov_deg,
                       float aspect,
                       float znear,
                       float zfar);
Mat4    m4_view_fps(Vec3  pos,
                    float yaw,
                    float pitch);

AABB3   aabb_make(Vec3 min_pt, Vec3 max_pt);
AABB3   aabb_merge(AABB3 a, AABB3 b);
int     aabb_intersects(AABB3 a, AABB3 b);
int     ray_intersect_aabb(Ray3 ray, AABB3 box, float max_t, float *out_t);
int     ray_intersect_tri(Ray3 ray,
                          Vec3 v0,
                          Vec3 v1,
                          Vec3 v2,
                          float max_t,
                          float *out_t);
void    frustum_from_vp(Frustum *f, Mat4 vp);
int     frustum_test_aabb(const Frustum *f, AABB3 box);

#endif
