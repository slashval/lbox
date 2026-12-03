#include    <math.h>
#include    <string.h>
#include    "math3d.h"

Vec2 v2_make(float x, float y) {

    Vec2    v;

    v.x = x;
    v.y = y;

    return v;

}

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

float v3_len_sq(Vec3 v) {

    return v3_dot(v, v);

}

Vec3 v3_norm(Vec3 v) {

    float   len;
    float   inv;

    len = v3_len(v);

    if (len < 0.000001f) { return v3_make(0.0f, 0.0f, 0.0f); }

    inv = 1.0f / len;

    return v3_scale(v, inv);

}

Vec3 v3_lerp(Vec3 a, Vec3 b, float t) {

    return v3_make(a.x + ((b.x - a.x) * t),
                   a.y + ((b.y - a.y) * t),
                   a.z + ((b.z - a.z) * t));

}

Vec3 v3_min(Vec3 a, Vec3 b) {

    return v3_make(a.x < b.x ? a.x : b.x,
                   a.y < b.y ? a.y : b.y,
                   a.z < b.z ? a.z : b.z);

}

Vec3 v3_max(Vec3 a, Vec3 b) {

    return v3_make(a.x > b.x ? a.x : b.x,
                   a.y > b.y ? a.y : b.y,
                   a.z > b.z ? a.z : b.z);

}

Vec3 v3_reflect(Vec3 v, Vec3 n) {

    float   d;

    d = 2.0f * v3_dot(v, n);

    return v3_sub(v, v3_scale(n, d));

}

Mat4 m4_identity(void) {

    Mat4    r;

    memset(&r, 0, sizeof(r));

    r.m[0][0] = 1.0f;
    r.m[1][1] = 1.0f;
    r.m[2][2] = 1.0f;
    r.m[3][3] = 1.0f;

    return r;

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

Vec3 m4_mul_point(Mat4 m, Vec3 p) {

    return v3_make((m.m[0][0] * p.x) + (m.m[0][1] * p.y) + (m.m[0][2] * p.z) + m.m[0][3],
                   (m.m[1][0] * p.x) + (m.m[1][1] * p.y) + (m.m[1][2] * p.z) + m.m[1][3],
                   (m.m[2][0] * p.x) + (m.m[2][1] * p.y) + (m.m[2][2] * p.z) + m.m[2][3]);

}

Vec3 m4_mul_dir(Mat4 m, Vec3 d) {

    return v3_make((m.m[0][0] * d.x) + (m.m[0][1] * d.y) + (m.m[0][2] * d.z),
                   (m.m[1][0] * d.x) + (m.m[1][1] * d.y) + (m.m[1][2] * d.z),
                   (m.m[2][0] * d.x) + (m.m[2][1] * d.y) + (m.m[2][2] * d.z));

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

    rx = m4_rot_x(pitch);
    ry = m4_rot_y(-yaw);
    tr = m4_translate(-pos.x, -pos.y, -pos.z);

    return m4_mul(rx, m4_mul(ry, tr));

}

AABB3 aabb_make(Vec3 min_pt, Vec3 max_pt) {

    AABB3   b;

    b.min = v3_min(min_pt, max_pt);
    b.max = v3_max(min_pt, max_pt);

    return b;

}

AABB3 aabb_merge(AABB3 a, AABB3 b) {

    AABB3   r;

    r.min = v3_min(a.min, b.min);
    r.max = v3_max(a.max, b.max);

    return r;

}

int aabb_intersects(AABB3 a, AABB3 b) {

    if (a.max.x < b.min.x || a.min.x > b.max.x) { return 0; }
    if (a.max.y < b.min.y || a.min.y > b.max.y) { return 0; }
    if (a.max.z < b.min.z || a.min.z > b.max.z) { return 0; }

    return 1;

}

int ray_intersect_aabb(Ray3 ray, AABB3 box, float max_t, float *out_t) {

    float   tmin;
    float   tmax;
    int     i;

    tmin = 0.0f;
    tmax = max_t;

    for (i = 0; i < 3; ++i) {

        float   orig = (i == 0) ? ray.origin.x : (i == 1) ? ray.origin.y : ray.origin.z;
        float   dir  = (i == 0) ? ray.dir.x    : (i == 1) ? ray.dir.y    : ray.dir.z;
        float   bmin = (i == 0) ? box.min.x    : (i == 1) ? box.min.y    : box.min.z;
        float   bmax = (i == 0) ? box.max.x    : (i == 1) ? box.max.y    : box.max.z;

        if (dir > -0.000001f && dir < 0.000001f) {

            if (orig < bmin || orig > bmax) { return 0; }

        } else {

            float   inv = 1.0f / dir;
            float   t1  = (bmin - orig) * inv;
            float   t2  = (bmax - orig) * inv;

            if (t1 > t2) {

                float   tmp = t1;

                t1 = t2;
                t2 = tmp;

            }

            if (t1 > tmin) { tmin = t1; }
            if (t2 < tmax) { tmax = t2; }

            if (tmin > tmax) { return 0; }

        }

    }

    if (out_t) { *out_t = tmin; }

    return 1;

}

int ray_intersect_tri(Ray3 ray,
                      Vec3 v0,
                      Vec3 v1,
                      Vec3 v2,
                      float max_t,
                      float *out_t) {

    Vec3    e1;
    Vec3    e2;
    Vec3    pvec;
    Vec3    tvec;
    Vec3    qvec;
    float   det;
    float   inv_det;
    float   u;
    float   v;
    float   t;

    e1   = v3_sub(v1, v0);
    e2   = v3_sub(v2, v0);
    pvec = v3_cross(ray.dir, e2);
    det  = v3_dot(e1, pvec);

    if (det > -0.000001f && det < 0.000001f) { return 0; }

    inv_det = 1.0f / det;
    tvec    = v3_sub(ray.origin, v0);
    u       = v3_dot(tvec, pvec) * inv_det;

    if (u < 0.0f || u > 1.0f) { return 0; }

    qvec = v3_cross(tvec, e1);
    v    = v3_dot(ray.dir, qvec) * inv_det;

    if (v < 0.0f || (u + v) > 1.0f) { return 0; }

    t = v3_dot(e2, qvec) * inv_det;

    if (t <= 0.0001f || t > max_t) { return 0; }

    if (out_t) { *out_t = t; }

    return 1;

}

static Plane3 norm_plane(float a, float b, float c, float d) {

    Plane3  p;
    float   len;

    len = (float)sqrt((double)((a * a) + (b * b) + (c * c)));

    if (len < 0.000001f) {

        p.n = v3_make(0.0f, 1.0f, 0.0f);
        p.d = 0.0f;

        return p;

    }

    p.n = v3_make(a / len, b / len, c / len);
    p.d = d / len;

    return p;

}

void frustum_from_vp(Frustum *f, Mat4 vp) {

    if (!f) { return; }

    f -> planes[0] = norm_plane(vp.m[3][0] + vp.m[0][0],
                                vp.m[3][1] + vp.m[0][1],
                                vp.m[3][2] + vp.m[0][2],
                                vp.m[3][3] + vp.m[0][3]);

    f -> planes[1] = norm_plane(vp.m[3][0] - vp.m[0][0],
                                vp.m[3][1] - vp.m[0][1],
                                vp.m[3][2] - vp.m[0][2],
                                vp.m[3][3] - vp.m[0][3]);

    f -> planes[2] = norm_plane(vp.m[3][0] + vp.m[1][0],
                                vp.m[3][1] + vp.m[1][1],
                                vp.m[3][2] + vp.m[1][2],
                                vp.m[3][3] + vp.m[1][3]);

    f -> planes[3] = norm_plane(vp.m[3][0] - vp.m[1][0],
                                vp.m[3][1] - vp.m[1][1],
                                vp.m[3][2] - vp.m[1][2],
                                vp.m[3][3] - vp.m[1][3]);

    f -> planes[4] = norm_plane(vp.m[2][0],
                                vp.m[2][1],
                                vp.m[2][2],
                                vp.m[2][3]);

    f -> planes[5] = norm_plane(vp.m[3][0] - vp.m[2][0],
                                vp.m[3][1] - vp.m[2][1],
                                vp.m[3][2] - vp.m[2][2],
                                vp.m[3][3] - vp.m[2][3]);

}

int frustum_test_aabb(const Frustum *f, AABB3 box) {

    int     i;

    if (!f) { return 1; }

    for (i = 0; i < 6; ++i) {

        Plane3  p = f -> planes[i];
        Vec3    pv;

        pv.x = (p.n.x >= 0.0f) ? box.max.x : box.min.x;
        pv.y = (p.n.y >= 0.0f) ? box.max.y : box.min.y;
        pv.z = (p.n.z >= 0.0f) ? box.max.z : box.min.z;

        if (v3_dot(p.n, pv) + p.d < 0.0f) { return 0; }

    }

    return 1;

}

Vec3 v3_clamp(Vec3 v, float min_v, float max_v) {

    Vec3    r;

    r.x = (v.x < min_v) ? min_v : ((v.x > max_v) ? max_v : v.x);
    r.y = (v.y < min_v) ? min_v : ((v.y > max_v) ? max_v : v.y);
    r.z = (v.z < min_v) ? min_v : ((v.z > max_v) ? max_v : v.z);

    return r;

}

Vec3 v3_clamp_len(Vec3 v, float max_len) {

    float   len_sq = v3_len_sq(v);

    if (len_sq > (max_len * max_len) && len_sq > 0.000001f) {

        float   inv = max_len / (float)sqrt((double)len_sq);

        return v3_scale(v, inv);

    }

    return v;

}

Vec3 v3_mul_comp(Vec3 a, Vec3 b) {

    return v3_make(a.x * b.x, a.y * b.y, a.z * b.z);

}

Vec3 v3_abs(Vec3 v) {

    Vec3    r;

    r.x = (v.x < 0.0f) ? -v.x : v.x;
    r.y = (v.y < 0.0f) ? -v.y : v.y;
    r.z = (v.z < 0.0f) ? -v.z : v.z;

    return r;

}

Mat3 m3_identity(void) {

    Mat3    m;
    int     i;
    int     j;

    for (i = 0; i < 3; ++i) {

        for (j = 0; j < 3; ++j) { m.m[i][j] = (i == j) ? 1.0f : 0.0f; }

    }

    return m;

}

Mat3 m3_mul(Mat3 a, Mat3 b) {

    Mat3    r;
    int     i;
    int     j;

    for (i = 0; i < 3; ++i) {

        for (j = 0; j < 3; ++j) {

            r.m[i][j] = (a.m[i][0] * b.m[0][j]) +
                        (a.m[i][1] * b.m[1][j]) +
                        (a.m[i][2] * b.m[2][j]);

        }

    }

    return r;

}

Mat3 m3_transpose(Mat3 a) {

    Mat3    r;
    int     i;
    int     j;

    for (i = 0; i < 3; ++i) {

        for (j = 0; j < 3; ++j) { r.m[i][j] = a.m[j][i]; }

    }

    return r;

}

Vec3 m3_mul_v3(Mat3 a, Vec3 v) {

    Vec3    r;

    r.x = (a.m[0][0] * v.x) + (a.m[0][1] * v.y) + (a.m[0][2] * v.z);
    r.y = (a.m[1][0] * v.x) + (a.m[1][1] * v.y) + (a.m[1][2] * v.z);
    r.z = (a.m[2][0] * v.x) + (a.m[2][1] * v.y) + (a.m[2][2] * v.z);

    return r;

}

Quat quat_identity(void) {

    Quat    q;

    q.x = 0.0f;
    q.y = 0.0f;
    q.z = 0.0f;
    q.w = 1.0f;

    return q;

}

Quat quat_make(float x, float y, float z, float w) {

    Quat    q;

    q.x = x;
    q.y = y;
    q.z = z;
    q.w = w;

    return q;

}

Quat quat_norm(Quat q) {

    float   len_sq = (q.x * q.x) + (q.y * q.y) + (q.z * q.z) + (q.w * q.w);

    if (len_sq < 0.000001f) { return quat_identity(); }

    {

        float   inv = 1.0f / (float)sqrt((double)len_sq);
        Quat    r;

        r.x = q.x * inv;
        r.y = q.y * inv;
        r.z = q.z * inv;
        r.w = q.w * inv;

        return r;

    }

}

Quat quat_mul(Quat a, Quat b) {

    Quat    r;

    r.x = (a.w * b.x) + (a.x * b.w) + (a.y * b.z) - (a.z * b.y);
    r.y = (a.w * b.y) - (a.x * b.z) + (a.y * b.w) + (a.z * b.x);
    r.z = (a.w * b.z) + (a.x * b.y) - (a.y * b.x) + (a.z * b.w);
    r.w = (a.w * b.w) - (a.x * b.x) - (a.y * b.y) - (a.z * b.z);

    return r;

}

Quat quat_from_axis_angle(Vec3 axis, float rad) {

    Vec3    n    = v3_norm(axis);
    float   half = rad * 0.5f;
    float   s    = (float)sin((double)half);
    float   c    = (float)cos((double)half);
    Quat    q;

    q.x = n.x * s;
    q.y = n.y * s;
    q.z = n.z * s;
    q.w = c;

    return quat_norm(q);

}

Quat quat_from_euler(float yaw, float pitch, float roll) {

    Quat    qy = quat_from_axis_angle(v3_make(0.0f, 1.0f, 0.0f), yaw);
    Quat    qx = quat_from_axis_angle(v3_make(1.0f, 0.0f, 0.0f), pitch);
    Quat    qz = quat_from_axis_angle(v3_make(0.0f, 0.0f, 1.0f), roll);

    return quat_norm(quat_mul(quat_mul(qy, qx), qz));

}

Quat quat_integrate(Quat q, Vec3 ang_vel, float dt) {

    Quat    w;
    Quat    dq;
    Quat    r;
    float   half_dt = 0.5f * dt;

    w.x = ang_vel.x;
    w.y = ang_vel.y;
    w.z = ang_vel.z;
    w.w = 0.0f;
    dq  = quat_mul(w, q);

    r.x = q.x + (dq.x * half_dt);
    r.y = q.y + (dq.y * half_dt);
    r.z = q.z + (dq.z * half_dt);
    r.w = q.w + (dq.w * half_dt);

    return quat_norm(r);

}

Vec3 quat_rotate_vec(Quat q, Vec3 v) {

    Vec3    u  = v3_make(q.x, q.y, q.z);
    Vec3    t  = v3_scale(v3_cross(u, v), 2.0f);
    Vec3    r0 = v3_add(v, v3_scale(t, q.w));

    return v3_add(r0, v3_cross(u, t));

}

void quat_to_axes(Quat q, Vec3 *out_x, Vec3 *out_y, Vec3 *out_z) {

    float   xx = q.x * q.x;
    float   yy = q.y * q.y;
    float   zz = q.z * q.z;
    float   xy = q.x * q.y;
    float   xz = q.x * q.z;
    float   yz = q.y * q.z;
    float   wx = q.w * q.x;
    float   wy = q.w * q.y;
    float   wz = q.w * q.z;

    if (out_x) {

        *out_x = v3_make(1.0f - (2.0f * (yy + zz)),
                         2.0f * (xy + wz),
                         2.0f * (xz - wy));

    }

    if (out_y) {

        *out_y = v3_make(2.0f * (xy - wz),
                         1.0f - (2.0f * (xx + zz)),
                         2.0f * (yz + wx));

    }

    if (out_z) {

        *out_z = v3_make(2.0f * (xz + wy),
                         2.0f * (yz - wx),
                         1.0f - (2.0f * (xx + yy)));

    }

}

Mat3 quat_to_mat3(Quat q) {

    Vec3    ax;
    Vec3    ay;
    Vec3    az;
    Mat3    m;

    quat_to_axes(q, &ax, &ay, &az);

    m.m[0][0] = ax.x;
    m.m[1][0] = ax.y;
    m.m[2][0] = ax.z;

    m.m[0][1] = ay.x;
    m.m[1][1] = ay.y;
    m.m[2][1] = ay.z;

    m.m[0][2] = az.x;
    m.m[1][2] = az.y;
    m.m[2][2] = az.z;

    return m;

}

Mat4 quat_to_mat4(Quat q, Vec3 pos) {

    Mat3    r = quat_to_mat3(q);
    Mat4    m = m4_identity();
    int     i;
    int     j;

    for (i = 0; i < 3; ++i) {

        for (j = 0; j < 3; ++j) { m.m[i][j] = r.m[i][j]; }

    }

    m.m[0][3] = pos.x;
    m.m[1][3] = pos.y;
    m.m[2][3] = pos.z;

    return m;

}
