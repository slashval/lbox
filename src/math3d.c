#include    <math.h>
#include    <string.h>
#include    "math3d.h"

Vec3 v3_make(float x, float y, float z) {

    Vec3    v;

    v.x = x;
    v.y = y;
    v.z = z;

    return v;

}

Vec3 v3_add(Vec3 a, Vec3 b) {

    return v3_make(a.x + b.x, a.y + b.y, a.z + b.z);    

}

Vec3 v3_sub(Vec3 a, Vec3 b) {

    return v3_make(a.x - b.x, a.y - b.y, a.z - b.z);

}

Vec3 v3_scale(Vec3 v, float s) {

    return v3_make(v.x * s, v.y * s, v.z * s);

}

float v3_dot(Vec3 a, Vec3 b) {

    return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);

}

Vec3 v3_cross(Vec3 a, Vec3 b) {

    return v3_make((a.y * b.z) - (a.z * b.y),
                   (a.z * b.x) - (a.x * b.z),
                   (a.x * b.y) - (a.y * b.x));

}

float v3_len(Vec3 v) {

    return (float)sqrt((double)v3_dot(v, v));

}

Vec3 v3_norm(Vec3 v) {

    float   len;
    float   inv;

    len   = v3_len(v);

    if (len < 0.000001f) {  return v3_make(0.0f, 0.0f, 0.0f); }

    inv   = 1.0f / len;

    return v3_scale(v, inv);

}

Mat4 m4_identity(void) {

    Mat4    r;

    memset(&r, 0, sizeof(r));

    r.m[0][0] = 1.0f;
    r.m[1][1] = 1.0f;
    r.m[2][2] = 1.0f;
    r.m[3][3] = 1.0f;

    return  r;


}

Mat4 m4_mul(Mat4 a, Mat4 b) {

    Mat4    r;
    int     row;
    int     col;

    for (row = 0; row < 4; ++row) {

        for (col = 0; col < 4; ++col) {

            r.m[row][col] = (a.m[row][0] * b.m[0][col]) +
                            (a.m[row][1] * b.m[1][col]) +
                            (a.m[row][2] * b.m[2][col]) +
                            (a.m[row][3] * b.m[3][col]);

        }

    }

    return r;

}

Vec4 m4_mul_v4(Mat4 m, Vec4 v) {

    Vec4    r;

    r.x = (m.m[0][0] * v.x) + (m.m[0][1] * v.y) + (m.m[0][2] * v.z) + (m.m[0][3] * v.w);
    r.y = (m.m[1][0] * v.x) + (m.m[1][1] * v.y) + (m.m[1][2] * v.z) + (m.m[1][3] * v.w);
    r.z = (m.m[2][0] * v.x) + (m.m[2][1] * v.y) + (m.m[2][2] * v.z) + (m.m[2][3] * v.w);
    r.w = (m.m[3][0] * v.x) + (m.m[3][1] * v.y) + (m.m[3][2] * v.z) + (m.m[3][3] * v.w);

    return r;

}

Mat4 m4_translate(float tx, float ty, float tz) {

    Mat4    r;

    r         = m4_identity();
    r.m[0][3] = tx;
    r.m[1][3] = ty;
    r.m[2][3] = tz;

    return r;

}

Mat4 m4_rot_x(float rad) {

    Mat4    r;
    float   c;
    float   s;

    c         = (float)cos((double)rad);
    s         = (float)sin((double)rad);
    r         = m4_identity();
    r.m[1][1] =  c;
    r.m[1][2] = -s;
    r.m[2][1] =  s;
    r.m[2][2] =  c;

    return r;

}

Mat4 m4_rot_y(float rad) {

    Mat4    r;
    float   c;
    float   s;

    c         = (float)cos((double)rad);
    s         = (float)sin((double)rad);
    r         = m4_identity();
    r.m[0][0] =  c;
    r.m[0][2] =  s;
    r.m[2][0] = -s;
    r.m[2][2] =  c;

    return r;

}

Mat4 m4_rot_z(float rad) {

    Mat4    r;
    float   c;
    float   s;

    c         = (float)cos((double)rad);
    s         = (float)sin((double)rad);
    r         = m4_identity();
    r.m[0][0] =  c;
    r.m[0][1] = -s;
    r.m[1][0] =  s;
    r.m[1][1] =  c;

    return r;

}

Mat4 m4_perspective(float fov_deg, float aspect, float znear, float zfar) {

    Mat4    r;
    float   f;
    float   inv_range;

    memset(&r, 0, sizeof(r));

    f         = 1.0f / (float)tan((double)DEG2RAD(fov_deg * 0.5f));
    inv_range = 1.0f / (zfar - znear);

    r.m[0][0] = f / aspect;
    r.m[1][1] = f;
    r.m[2][2] = zfar * inv_range;
    r.m[2][3] = -(zfar * znear) * inv_range;
    r.m[3][2] = 1.0f;

    return r;

}

Mat4 m4_view_fps(Vec3 pos, float yaw, float pitch) {

    Mat4    rx;
    Mat4    ry;
    Mat4    tr;

    rx = m4_rot_x(-pitch);
    ry = m4_rot_y(-yaw);
    tr = m4_translate(-pos.x, -pos.y, -pos.z);

    return m4_mul(rx, m4_mul(ry, tr));

}