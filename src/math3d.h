#ifndef     MATH3D_H
#define     MATH3D_H

#define     PI          3.14159265358979323846f
#define     DEG2RAD(d)  ((d) * (PI / 180.0f))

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

    float   m[4][4];

} Mat4;

Vec3    v3_make(float x, float y, float z);
Vec3    v3_add(Vec3 a, Vec3 b);
Vec3    v3_sub(Vec3 a, Vec3 b);
Vec3    v3_scale(Vec3 v, float s);
float   v3_dot(Vec3 a, Vec3 b);
Vec3    v3_cross(Vec3 a, Vec3 b);
float   v3_len(Vec3 v);
Vec3    v3_norm(Vec3 v);

Mat4    m4_identity(void);
Mat4    m4_mul(Mat4 a, Mat4 b);
Vec4    m4_mul_v4(Mat4 m, Vec4 v);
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

#endif