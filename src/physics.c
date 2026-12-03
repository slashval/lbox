#include    "physics.h"
#include    <math.h>
#include    <string.h>

static float phys_absf(float x) {

    return (x < 0.0f) ? -x : x;

}

static float phys_clampf(float v, float lo, float hi) {

    if (v < lo) { return lo; }
    if (v > hi) { return hi; }

    return v;

}

static Vec3 compute_aabb_center(AABB3 box) {

    return v3_make((box.min.x + box.max.x) * 0.5f,
                   (box.min.y + box.max.y) * 0.5f,
                   (box.min.z + box.max.z) * 0.5f);

}

static Vec3 compute_aabb_he(AABB3 box) {

    return v3_make((box.max.x - box.min.x) * 0.5f,
                   (box.max.y - box.min.y) * 0.5f,
                   (box.max.z - box.min.z) * 0.5f);

}

static void update_body_inertia_and_aabb(PhysBody *b) {

    Vec3    ax;
    Vec3    ay;
    Vec3    az;
    Mat3    rot;
    Mat3    inv_rot;
    Mat3    scaled;

    if (!b || !b -> active) { return; }

    quat_to_axes(b -> orient, &ax, &ay, &az);

    if (b -> inv_mass > 0.0f && !b -> is_kinematic) {

        rot.m[0][0] = ax.x; rot.m[0][1] = ay.x; rot.m[0][2] = az.x;
        rot.m[1][0] = ax.y; rot.m[1][1] = ay.y; rot.m[1][2] = az.y;
        rot.m[2][0] = ax.z; rot.m[2][1] = ay.z; rot.m[2][2] = az.z;

        inv_rot = m3_transpose(rot);

        scaled.m[0][0] = rot.m[0][0] * b -> inv_inertia_local.x;
        scaled.m[1][0] = rot.m[1][0] * b -> inv_inertia_local.x;
        scaled.m[2][0] = rot.m[2][0] * b -> inv_inertia_local.x;

        scaled.m[0][1] = rot.m[0][1] * b -> inv_inertia_local.y;
        scaled.m[1][1] = rot.m[1][1] * b -> inv_inertia_local.y;
        scaled.m[2][1] = rot.m[2][1] * b -> inv_inertia_local.y;

        scaled.m[0][2] = rot.m[0][2] * b -> inv_inertia_local.z;
        scaled.m[1][2] = rot.m[1][2] * b -> inv_inertia_local.z;
        scaled.m[2][2] = rot.m[2][2] * b -> inv_inertia_local.z;

        b -> inv_inertia_world = m3_mul(scaled, inv_rot);

    } else {

        memset(&b -> inv_inertia_world, 0, sizeof(b -> inv_inertia_world));

    }

    if (b -> shape == PHYS_SHAPE_SPHERE) {

        float   r = b -> radius;

        b -> aabb.min = v3_sub(b -> pos, v3_make(r, r, r));
        b -> aabb.max = v3_add(b -> pos, v3_make(r, r, r));

    } else {

        Vec3    he = b -> half_extents;
        float   ex = (phys_absf(ax.x) * he.x) + (phys_absf(ay.x) * he.y) + (phys_absf(az.x) * he.z);
        float   ey = (phys_absf(ax.y) * he.x) + (phys_absf(ay.y) * he.y) + (phys_absf(az.y) * he.z);
        float   ez = (phys_absf(ax.z) * he.x) + (phys_absf(ay.z) * he.y) + (phys_absf(az.z) * he.z);

        b -> aabb.min = v3_sub(b -> pos, v3_make(ex, ey, ez));
        b -> aabb.max = v3_add(b -> pos, v3_make(ex, ey, ez));

    }

}

static int add_contact(PhysContact *contacts,
                       int *count,
                       int body_a,
                       int body_b,
                       Vec3 point,
                       Vec3 normal,
                       float depth) {

    PhysContact    *c;

    if (*count >= PHYS_MAX_CONTACTS || depth <= 0.0f) { return 0; }

    c         = &contacts[(*count)++];
    c -> body_a = body_a;
    c -> body_b = body_b;
    c -> point  = point;
    c -> normal = normal;
    c -> depth  = depth;

    return 1;

}

static float obb_support_radius(const Vec3 axes[3], Vec3 he, Vec3 dir) {

    return (phys_absf(v3_dot(axes[0], dir)) * he.x) +
           (phys_absf(v3_dot(axes[1], dir)) * he.y) +
           (phys_absf(v3_dot(axes[2], dir)) * he.z);

}

static void obb_corner(Vec3 center, const Vec3 axes[3], Vec3 he, int idx, Vec3 *out_pt) {

    float   sx = (idx & 1) ? 1.0f : -1.0f;
    float   sy = (idx & 2) ? 1.0f : -1.0f;
    float   sz = (idx & 4) ? 1.0f : -1.0f;
    Vec3    p  = center;

    p = v3_add(p, v3_scale(axes[0], sx * he.x));
    p = v3_add(p, v3_scale(axes[1], sy * he.y));
    p = v3_add(p, v3_scale(axes[2], sz * he.z));

    *out_pt = p;

}

static int point_in_obb_slop(Vec3 pt,
                             Vec3 center,
                             const Vec3 axes[3],
                             Vec3 he,
                             float slop) {

    Vec3    rel = v3_sub(pt, center);
    float   lx  = phys_absf(v3_dot(rel, axes[0]));
    float   ly  = phys_absf(v3_dot(rel, axes[1]));
    float   lz  = phys_absf(v3_dot(rel, axes[2]));

    return (lx <= he.x + slop) &&
           (ly <= he.y + slop) &&
           (lz <= he.z + slop);

}

static Vec3 support_edge_point(Vec3 center, const Vec3 axes[3], Vec3 he, int skip_axis, Vec3 dir) {

    Vec3    p = center;
    int     i;

    for (i = 0; i < 3; ++i) {

        float   ext;
        float   s;

        if (i == skip_axis) { continue; }

        ext = (i == 0) ? he.x : ((i == 1) ? he.y : he.z);
        s   = (v3_dot(axes[i], dir) >= 0.0f) ? ext : -ext;
        p   = v3_add(p, v3_scale(axes[i], s));

    }

    return p;

}

static Vec3 closest_midpoint_lines(Vec3 p0, Vec3 d0, Vec3 p1, Vec3 d1) {

    Vec3    r  = v3_sub(p0, p1);
    float   a  = v3_dot(d0, d0);
    float   e  = v3_dot(d1, d1);
    float   f  = v3_dot(d1, r);
    float   c  = v3_dot(d0, r);
    float   b  = v3_dot(d0, d1);
    float   dn = (a * e) - (b * b);
    float   s  = 0.0f;
    float   t  = 0.0f;

    if (dn > 0.0001f) {

        s = ((b * f) - (c * e)) / dn;
        t = ((a * f) - (b * c)) / dn;

    }

    {

        Vec3    c0 = v3_add(p0, v3_scale(d0, s));
        Vec3    c1 = v3_add(p1, v3_scale(d1, t));

        return v3_scale(v3_add(c0, c1), 0.5f);

    }

}

static void collide_obb_obb(Vec3 ca,
                            const Vec3 ax[3],
                            Vec3 ea,
                            Vec3 cb,
                            const Vec3 bx[3],
                            Vec3 eb,
                            int body_a,
                            int body_b,
                            PhysContact *contacts,
                            int *count) {

    float   r_mat[3][3];
    float   abs_r[3][3];
    float   t_a[3];
    Vec3    d;
    int     i;
    int     j;
    float   min_pen   = 100000.0f;
    int     best_code = -1;
    Vec3    best_axis = v3_make(0.0f, 1.0f, 0.0f);

    d = v3_sub(ca, cb);

    for (i = 0; i < 3; ++i) {

        t_a[i] = v3_dot(d, ax[i]);

        for (j = 0; j < 3; ++j) {

            r_mat[i][j] = v3_dot(ax[i], bx[j]);
            abs_r[i][j] = phys_absf(r_mat[i][j]) + 0.00001f;

        }

    }

    for (i = 0; i < 3; ++i) {

        float   ra  = (i == 0) ? ea.x : ((i == 1) ? ea.y : ea.z);
        float   rb  = (eb.x * abs_r[i][0]) + (eb.y * abs_r[i][1]) + (eb.z * abs_r[i][2]);
        float   pen = (ra + rb) - phys_absf(t_a[i]);

        if (pen <= 0.0f) { return; }

        if (pen < min_pen) {

            min_pen   = pen;
            best_code = i;
            best_axis = ax[i];

        }

    }

    for (j = 0; j < 3; ++j) {

        float   ra   = (ea.x * abs_r[0][j]) + (ea.y * abs_r[1][j]) + (ea.z * abs_r[2][j]);
        float   rb   = (j == 0) ? eb.x : ((j == 1) ? eb.y : eb.z);
        float   dist = phys_absf(v3_dot(d, bx[j]));
        float   pen  = (ra + rb) - dist;

        if (pen <= 0.0f) { return; }

        if (pen < min_pen) {

            min_pen   = pen;
            best_code = 3 + j;
            best_axis = bx[j];

        }

    }

    for (i = 0; i < 3; ++i) {

        for (j = 0; j < 3; ++j) {

            Vec3    axis = v3_cross(ax[i], bx[j]);
            float   lsq  = v3_len_sq(axis);
            float   inv_len;
            float   ra;
            float   rb;
            float   dist;
            float   pen;

            if (lsq < 0.0001f) { continue; }

            inv_len = 1.0f / (float)sqrt((double)lsq);
            axis    = v3_scale(axis, inv_len);
            ra      = obb_support_radius(ax, ea, axis);
            rb      = obb_support_radius(bx, eb, axis);
            dist    = phys_absf(v3_dot(d, axis));
            pen     = (ra + rb) - dist;

            if (pen <= 0.0f) { return; }

            if ((pen * 1.02f) < min_pen) {

                min_pen   = pen;
                best_code = 6 + (i * 3) + j;
                best_axis = axis;

            }

        }

    }

    if (best_code < 0) { return; }

    if (v3_dot(best_axis, d) < 0.0f) { best_axis = v3_scale(best_axis, -1.0f); }

    if (best_code < 6) {

        float   max_b     = v3_dot(cb, best_axis) + obb_support_radius(bx, eb, best_axis);
        float   min_a     = v3_dot(ca, best_axis) - obb_support_radius(ax, ea, best_axis);
        int     added     = 0;
        int     k;
        float   slop      = 0.025f;

        for (k = 0; k < 8 && added < 4; ++k) {

            Vec3    pt;

            obb_corner(ca, ax, ea, k, &pt);

            if (point_in_obb_slop(pt, cb, bx, eb, slop)) {

                float   depth = max_b - v3_dot(pt, best_axis);

                if (depth > 0.0f) {

                    if (depth > min_pen * 1.5f) { depth = min_pen; }

                    add_contact(contacts, count, body_a, body_b, pt, best_axis, depth);
                    ++added;

                }

            }

        }

        if (added < 4) {

            for (k = 0; k < 8 && added < 4; ++k) {

                Vec3    pt;

                obb_corner(cb, bx, eb, k, &pt);

                if (point_in_obb_slop(pt, ca, ax, ea, slop)) {

                    float   depth = v3_dot(pt, best_axis) - min_a;

                    if (depth > 0.0f) {

                        if (depth > min_pen * 1.5f) { depth = min_pen; }

                        add_contact(contacts, count, body_a, body_b, pt, best_axis, depth);
                        ++added;

                    }

                }

            }

        }

        if (added == 0) {

            Vec3    pa = v3_sub(ca, v3_scale(best_axis, obb_support_radius(ax, ea, best_axis)));
            Vec3    pb = v3_add(cb, v3_scale(best_axis, obb_support_radius(bx, eb, best_axis)));

            add_contact(contacts,
                        count,
                        body_a,
                        body_b,
                        v3_scale(v3_add(pa, pb), 0.5f),
                        best_axis,
                        min_pen);

        }

    } else {

        int     ai = (best_code - 6) / 3;
        int     bj = (best_code - 6) % 3;
        Vec3    pa = support_edge_point(ca, ax, ea, ai, v3_scale(best_axis, -1.0f));
        Vec3    pb = support_edge_point(cb, bx, eb, bj, best_axis);
        Vec3    pt = closest_midpoint_lines(pa, ax[ai], pb, bx[bj]);

        add_contact(contacts, count, body_a, body_b, pt, best_axis, min_pen);

    }

}

static void collide_sphere_obb(Vec3 sp,
                               float radius,
                               Vec3 bc,
                               const Vec3 bx[3],
                               Vec3 be,
                               int body_a,
                               int body_b,
                               int flip_normal,
                               PhysContact *contacts,
                               int *count) {

    Vec3    rel   = v3_sub(sp, bc);
    float   lx    = v3_dot(rel, bx[0]);
    float   ly    = v3_dot(rel, bx[1]);
    float   lz    = v3_dot(rel, bx[2]);
    float   cx    = phys_clampf(lx, -be.x, be.x);
    float   cy    = phys_clampf(ly, -be.y, be.y);
    float   cz    = phys_clampf(lz, -be.z, be.z);
    Vec3    closest;
    Vec3    diff;
    float   dsq;
    Vec3    n;
    float   depth;

    closest = bc;
    closest = v3_add(closest, v3_scale(bx[0], cx));
    closest = v3_add(closest, v3_scale(bx[1], cy));
    closest = v3_add(closest, v3_scale(bx[2], cz));
    diff    = v3_sub(sp, closest);
    dsq     = v3_len_sq(diff);

    if (dsq >= (radius * radius)) { return; }

    if (dsq > 0.000001f) {

        float   dist = (float)sqrt((double)dsq);

        n     = v3_scale(diff, 1.0f / dist);
        depth = radius - dist;

    } else {

        float   dx = be.x - phys_absf(lx);
        float   dy = be.y - phys_absf(ly);
        float   dz = be.z - phys_absf(lz);

        if (dx <= dy && dx <= dz) {

            n     = v3_scale(bx[0], (lx >= 0.0f) ? 1.0f : -1.0f);
            depth = radius + dx;

        } else if (dy <= dz) {

            n     = v3_scale(bx[1], (ly >= 0.0f) ? 1.0f : -1.0f);
            depth = radius + dy;

        } else {

            n     = v3_scale(bx[2], (lz >= 0.0f) ? 1.0f : -1.0f);
            depth = radius + dz;

        }

        closest = sp;

    }

    if (flip_normal) { n = v3_scale(n, -1.0f); }

    add_contact(contacts, count, body_a, body_b, closest, n, depth);

}

static float ramp_surface_y_and_normal(const PhysStaticCol *sc,
                                       float x,
                                       float z,
                                       Vec3 *out_normal) {

    float   t;
    float   dy = sc -> bounds.max.y - sc -> bounds.min.y;
    Vec3    n  = v3_make(0.0f, 1.0f, 0.0f);

    if (sc -> ramp_dir == 0) {

        float   span = sc -> bounds.max.x - sc -> bounds.min.x;

        t = (span > 0.001f) ? ((x - sc -> bounds.min.x) / span) : 0.0f;
        n = v3_norm(v3_make(-dy, span, 0.0f));

    } else if (sc -> ramp_dir == 1) {

        float   span = sc -> bounds.max.x - sc -> bounds.min.x;

        t = (span > 0.001f) ? ((sc -> bounds.max.x - x) / span) : 0.0f;
        n = v3_norm(v3_make(dy, span, 0.0f));

    } else if (sc -> ramp_dir == 2) {

        float   span = sc -> bounds.max.z - sc -> bounds.min.z;

        t = (span > 0.001f) ? ((z - sc -> bounds.min.z) / span) : 0.0f;
        n = v3_norm(v3_make(0.0f, span, -dy));

    } else {

        float   span = sc -> bounds.max.z - sc -> bounds.min.z;

        t = (span > 0.001f) ? ((sc -> bounds.max.z - z) / span) : 0.0f;
        n = v3_norm(v3_make(0.0f, span, dy));

    }

    t = phys_clampf(t, 0.0f, 1.0f);

    if (out_normal) { *out_normal = n; }

    return sc -> bounds.min.y + (dy * t);

}

static void collide_body_vs_ramp(const PhysBody *b,
                                   int body_idx,
                                   const PhysStaticCol *sc,
                                   PhysContact *contacts,
                                   int *count) {

    Vec3    axes[3];
    int     k;

    if (!aabb_intersects(b -> aabb, sc -> bounds)) { return; }

    if (b -> shape == PHYS_SHAPE_SPHERE) {

        float   qx = phys_clampf(b -> pos.x, sc -> bounds.min.x, sc -> bounds.max.x);
        float   qz = phys_clampf(b -> pos.z, sc -> bounds.min.z, sc -> bounds.max.z);
        Vec3    rn;
        float   ry = ramp_surface_y_and_normal(sc, qx, qz, &rn);
        Vec3    surf_pt = v3_make(qx, ry, qz);
        float   dist;

        if (b -> pos.y < sc -> bounds.min.y - b -> radius) { return; }

        dist = v3_dot(v3_sub(b -> pos, surf_pt), rn);

        if (dist < b -> radius && dist > -0.6f) {

            add_contact(contacts,
                        count,
                        body_idx,
                        -1,
                        v3_sub(b -> pos, v3_scale(rn, dist)),
                        rn,
                        b -> radius - dist);

        }

        return;

    }

    quat_to_axes(b -> orient, &axes[0], &axes[1], &axes[2]);

    for (k = 0; k < 8; ++k) {

        Vec3    pt;
        Vec3    rn;
        float   ry;

        obb_corner(b -> pos, axes, b -> half_extents, k, &pt);

        if (pt.x < sc -> bounds.min.x - 0.02f || pt.x > sc -> bounds.max.x + 0.02f ||
            pt.z < sc -> bounds.min.z - 0.02f || pt.z > sc -> bounds.max.z + 0.02f) {

            continue;

        }

        ry = ramp_surface_y_and_normal(sc, pt.x, pt.z, &rn);

        if (pt.y < ry && pt.y > sc -> bounds.min.y - 0.2f) {

            float   depth = (ry - pt.y) * rn.y;

            if (depth > 0.0f) {

                add_contact(contacts, count, body_idx, -1, pt, rn, depth);

            }

        }

    }

}

static void collide_body_vs_static(const PhysBody *b,
                                     int body_idx,
                                     const PhysStaticCol *sc,
                                     PhysContact *contacts,
                                     int *count) {

    Vec3    id_axes[3];
    Vec3    sc_center;
    Vec3    sc_he;

    if (!sc -> solid || !aabb_intersects(b -> aabb, sc -> bounds)) { return; }

    if (sc -> type == 1) {

        collide_body_vs_ramp(b, body_idx, sc, contacts, count);

        return;

    }

    id_axes[0] = v3_make(1.0f, 0.0f, 0.0f);
    id_axes[1] = v3_make(0.0f, 1.0f, 0.0f);
    id_axes[2] = v3_make(0.0f, 0.0f, 1.0f);
    sc_center  = compute_aabb_center(sc -> bounds);
    sc_he      = compute_aabb_he(sc -> bounds);

    if (b -> shape == PHYS_SHAPE_SPHERE) {

        collide_sphere_obb(b -> pos,
                           b -> radius,
                           sc_center,
                           id_axes,
                           sc_he,
                           body_idx,
                           -1,
                           0,
                           contacts,
                           count);

    } else {

        Vec3    b_axes[3];

        quat_to_axes(b -> orient, &b_axes[0], &b_axes[1], &b_axes[2]);
        collide_obb_obb(b -> pos,
                        b_axes,
                        b -> half_extents,
                        sc_center,
                        id_axes,
                        sc_he,
                        body_idx,
                        -1,
                        contacts,
                        count);

    }

}

static void collide_body_pair(const PhysBody *a,
                              int ia,
                              const PhysBody *b,
                              int ib,
                              PhysContact *contacts,
                              int *count) {

    if (!aabb_intersects(a -> aabb, b -> aabb)) { return; }

    if (a -> sleeping && b -> sleeping) { return; }

    if (a -> inv_mass == 0.0f && b -> inv_mass == 0.0f) { return; }

    if (a -> shape == PHYS_SHAPE_SPHERE && b -> shape == PHYS_SHAPE_SPHERE) {

        Vec3    diff = v3_sub(a -> pos, b -> pos);
        float   rsum = a -> radius + b -> radius;
        float   dsq  = v3_len_sq(diff);

        if (dsq < (rsum * rsum)) {

            Vec3    n;
            float   dist;
            Vec3    pt;

            if (dsq > 0.000001f) {

                dist = (float)sqrt((double)dsq);
                n    = v3_scale(diff, 1.0f / dist);

            } else {

                dist = 0.0f;
                n    = v3_make(0.0f, 1.0f, 0.0f);

            }

            pt = v3_add(b -> pos, v3_scale(n, b -> radius));
            add_contact(contacts, count, ia, ib, pt, n, rsum - dist);

        }

    } else if (a -> shape == PHYS_SHAPE_SPHERE && b -> shape == PHYS_SHAPE_BOX) {

        Vec3    b_axes[3];

        quat_to_axes(b -> orient, &b_axes[0], &b_axes[1], &b_axes[2]);
        collide_sphere_obb(a -> pos,
                           a -> radius,
                           b -> pos,
                           b_axes,
                           b -> half_extents,
                           ia,
                           ib,
                           0,
                           contacts,
                           count);

    } else if (a -> shape == PHYS_SHAPE_BOX && b -> shape == PHYS_SHAPE_SPHERE) {

        Vec3    a_axes[3];

        quat_to_axes(a -> orient, &a_axes[0], &a_axes[1], &a_axes[2]);
        collide_sphere_obb(b -> pos,
                           b -> radius,
                           a -> pos,
                           a_axes,
                           a -> half_extents,
                           ia,
                           ib,
                           1,
                           contacts,
                           count);

    } else {

        Vec3    a_axes[3];
        Vec3    b_axes[3];

        quat_to_axes(a -> orient, &a_axes[0], &a_axes[1], &a_axes[2]);
        quat_to_axes(b -> orient, &b_axes[0], &b_axes[1], &b_axes[2]);
        collide_obb_obb(a -> pos,
                        a_axes,
                        a -> half_extents,
                        b -> pos,
                        b_axes,
                        b -> half_extents,
                        ia,
                        ib,
                        contacts,
                        count);

    }

}

static void solve_contact_velocity(PhysWorld *pw, const PhysContact *c) {

    PhysBody   *a    = &pw -> bodies[c -> body_a];
    PhysBody   *b    = (c -> body_b >= 0) ? &pw -> bodies[c -> body_b] : NULL;
    Vec3        ra   = v3_sub(c -> point, a -> pos);
    Vec3        rb   = b ? v3_sub(c -> point, b -> pos) : v3_make(0.0f, 0.0f, 0.0f);
    Vec3        va;
    Vec3        vb;
    Vec3        v_rel;
    float       vn;
    Vec3        ra_x_n;
    Vec3        rb_x_n;
    Vec3        ia_term;
    Vec3        ib_term;
    float       denom;
    float       rest;
    float       jn;
    Vec3        imp_n;
    Vec3        vt;
    float       vt_len;

    va    = v3_add(a -> vel, v3_cross(a -> ang_vel, ra));
    vb    = b ? v3_add(b -> vel, v3_cross(b -> ang_vel, rb)) : v3_make(0.0f, 0.0f, 0.0f);
    v_rel = v3_sub(va, vb);
    vn    = v3_dot(v_rel, c -> normal);

    if (vn > 0.0f) { return; }

    ra_x_n  = v3_cross(ra, c -> normal);
    ia_term = v3_cross(m3_mul_v3(a -> inv_inertia_world, ra_x_n), ra);
    denom   = a -> inv_mass + v3_dot(ia_term, c -> normal);

    if (b) {

        rb_x_n  = v3_cross(rb, c -> normal);
        ib_term = v3_cross(m3_mul_v3(b -> inv_inertia_world, rb_x_n), rb);
        denom  += b -> inv_mass + v3_dot(ib_term, c -> normal);

    }

    if (denom < 0.00001f) { return; }

    rest = b ? ((a -> restitution < b -> restitution) ? a -> restitution : b -> restitution)
             : a -> restitution;

    if (vn > -1.1f) { rest = 0.0f; }

    jn    = -(1.0f + rest) * vn / denom;

    if (jn < 0.0f) { jn = 0.0f; }

    imp_n = v3_scale(c -> normal, jn);

    if (!a -> is_kinematic && a -> inv_mass > 0.0f) {

        a -> vel     = v3_add(a -> vel, v3_scale(imp_n, a -> inv_mass));
        a -> ang_vel = v3_add(a -> ang_vel, m3_mul_v3(a -> inv_inertia_world, v3_cross(ra, imp_n)));

    }

    if (b && !b -> is_kinematic && b -> inv_mass > 0.0f) {

        b -> vel     = v3_sub(b -> vel, v3_scale(imp_n, b -> inv_mass));
        b -> ang_vel = v3_sub(b -> ang_vel, m3_mul_v3(b -> inv_inertia_world, v3_cross(rb, imp_n)));

    }

    va    = v3_add(a -> vel, v3_cross(a -> ang_vel, ra));
    vb    = b ? v3_add(b -> vel, v3_cross(b -> ang_vel, rb)) : v3_make(0.0f, 0.0f, 0.0f);
    v_rel = v3_sub(va, vb);
    vt    = v3_sub(v_rel, v3_scale(c -> normal, v3_dot(v_rel, c -> normal)));
    vt_len = v3_len(vt);

    if (vt_len > 0.0001f) {

        Vec3    t       = v3_scale(vt, 1.0f / vt_len);
        Vec3    ra_x_t  = v3_cross(ra, t);
        Vec3    ia_t    = v3_cross(m3_mul_v3(a -> inv_inertia_world, ra_x_t), ra);
        float   denom_t = a -> inv_mass + v3_dot(ia_t, t);
        float   mu;
        float   jt;
        Vec3    imp_t;

        if (b) {

            Vec3    rb_x_t = v3_cross(rb, t);
            Vec3    ib_t   = v3_cross(m3_mul_v3(b -> inv_inertia_world, rb_x_t), rb);

            denom_t += b -> inv_mass + v3_dot(ib_t, t);

        }

        if (denom_t < 0.00001f) { return; }

        mu = b ? (float)sqrt((double)(a -> friction * b -> friction)) : a -> friction;
        jt = -v3_dot(v_rel, t) / denom_t;

        if (jt >  (jn * mu)) { jt =  jn * mu; }
        if (jt < -(jn * mu)) { jt = -(jn * mu); }

        imp_t = v3_scale(t, jt);

        if (!a -> is_kinematic && a -> inv_mass > 0.0f) {

            a -> vel     = v3_add(a -> vel, v3_scale(imp_t, a -> inv_mass));
            a -> ang_vel = v3_add(a -> ang_vel,
                                  m3_mul_v3(a -> inv_inertia_world, v3_cross(ra, imp_t)));

        }

        if (b && !b -> is_kinematic && b -> inv_mass > 0.0f) {

            b -> vel     = v3_sub(b -> vel, v3_scale(imp_t, b -> inv_mass));
            b -> ang_vel = v3_sub(b -> ang_vel,
                                  m3_mul_v3(b -> inv_inertia_world, v3_cross(rb, imp_t)));

        }

    }

}

static void solve_contact_position(PhysWorld *pw, const PhysContact *c) {

    PhysBody   *a    = &pw -> bodies[c -> body_a];
    PhysBody   *b    = (c -> body_b >= 0) ? &pw -> bodies[c -> body_b] : NULL;
    float       ma   = (a -> is_kinematic) ? 0.0f : a -> inv_mass;
    float       mb   = (b && !b -> is_kinematic) ? b -> inv_mass : 0.0f;
    float       msum = ma + mb;
    float       pen;
    Vec3        corr;

    if (msum <= 0.0f) { return; }

    pen = c -> depth - pw -> slop;

    if (pen <= 0.0f) { return; }

    corr = v3_scale(c -> normal, (pen / msum) * pw -> baumgarte);

    if (ma > 0.0f) { a -> pos = v3_add(a -> pos, v3_scale(corr, ma)); }
    if (mb > 0.0f) { b -> pos = v3_sub(b -> pos, v3_scale(corr, mb)); }

}

static void solve_joints(PhysWorld *pw, float dt) {

    int     i;

    for (i = 0; i < pw -> joint_count; ++i) {

        PhysJoint  *j = &pw -> joints[i];
        PhysBody   *a;
        PhysBody   *b;
        Vec3        wa;
        Vec3        wb;
        Vec3        delta;
        float       dist;
        Vec3        dir;
        float       err;
        float       ma;
        float       mb;
        float       msum;
        float       rel_v;
        Vec3        va;
        Vec3        vb;
        float       imp;

        if (!j -> active || j -> body_a < 0 || j -> body_a >= pw -> body_count) { continue; }

        a = &pw -> bodies[j -> body_a];

        if (!a -> active) { continue; }

        wa = v3_add(a -> pos, quat_rotate_vec(a -> orient, j -> local_a));
        b  = (j -> body_b >= 0 && j -> body_b < pw -> body_count) ? &pw -> bodies[j -> body_b] : NULL;

        if (b && !b -> active) { continue; }

        wb    = b ? v3_add(b -> pos, quat_rotate_vec(b -> orient, j -> local_b)) : j -> local_b;
        delta = v3_sub(wb, wa);
        dist  = v3_len(delta);

        if (dist < 0.0001f) { continue; }

        dir  = v3_scale(delta, 1.0f / dist);
        err  = dist - j -> rest_len;
        ma   = (a -> is_kinematic) ? 0.0f : a -> inv_mass;
        mb   = (b && !b -> is_kinematic) ? b -> inv_mass : 0.0f;
        msum = ma + mb;

        if (msum <= 0.0f) { continue; }

        va    = v3_add(a -> vel, v3_cross(a -> ang_vel, v3_sub(wa, a -> pos)));
        vb    = b ? v3_add(b -> vel, v3_cross(b -> ang_vel, v3_sub(wb, b -> pos)))
                  : v3_make(0.0f, 0.0f, 0.0f);
        rel_v = v3_dot(v3_sub(vb, va), dir);
        imp   = ((err * j -> stiffness / (dt > 0.001f ? dt : 0.001f)) + (rel_v * j -> damping)) / msum;

        if (ma > 0.0f) {

            phys_wake(a);
            phys_apply_impulse_at(a, v3_scale(dir, imp * ma), wa);

        }

        if (mb > 0.0f) {

            phys_wake(b);
            phys_apply_impulse_at(b, v3_scale(dir, -imp * mb), wb);

        }

    }

}

void phys_init(PhysWorld *pw) {

    if (!pw) { return; }

    memset(pw, 0, sizeof(*pw));

    pw -> gravity    = v3_make(0.0f, -18.0f, 0.0f);
    pw -> slop       = 0.006f;
    pw -> baumgarte  = 0.34f;
    pw -> iterations = 6;
    pw -> substeps   = 2;

}

void phys_clear_bodies(PhysWorld *pw) {

    if (!pw) { return; }

    pw -> body_count      = 0;
    pw -> joint_count     = 0;
    pw -> active_contacts = 0;

}

void phys_clear_statics(PhysWorld *pw) {

    if (!pw) { return; }

    pw -> static_count = 0;

}

int phys_add_static(PhysWorld *pw,
                    int type,
                    AABB3 bounds,
                    int ramp_dir,
                    int solid) {

    PhysStaticCol  *sc;

    if (!pw || pw -> static_count >= PHYS_MAX_STATIC) { return -1; }

    sc             = &pw -> statics[pw -> static_count];
    sc -> type     = type;
    sc -> bounds   = bounds;
    sc -> ramp_dir = ramp_dir;
    sc -> solid    = solid;

    return pw -> static_count++;

}

void phys_update_static(PhysWorld *pw,
                        int idx,
                        AABB3 bounds,
                        int solid) {

    if (!pw || idx < 0 || idx >= pw -> static_count) { return; }

    pw -> statics[idx].bounds = bounds;
    pw -> statics[idx].solid  = solid;

}

int phys_add_box(PhysWorld *pw,
                 Vec3 pos,
                 Vec3 half_extents,
                 float mass,
                 int tex_id,
                 u32 color) {

    PhysBody   *b;
    float       w;
    float       h;
    float       d;

    if (!pw || pw -> body_count >= PHYS_MAX_BODIES) { return -1; }

    b = &pw -> bodies[pw -> body_count];
    memset(b, 0, sizeof(*b));

    b -> active          = 1;
    b -> shape           = PHYS_SHAPE_BOX;
    b -> pos             = pos;
    b -> orient          = quat_identity();
    b -> half_extents    = half_extents;
    b -> radius          = v3_len(half_extents);
    b -> mass            = mass;
    b -> restitution     = 0.22f;
    b -> friction        = 0.62f;
    b -> linear_damping  = 0.04f;
    b -> angular_damping = 0.08f;
    b -> tex_id          = tex_id;
    b -> color           = color;
    b -> shader          = SHADER_STANDARD;

    if (mass > 0.0f) {

        w = half_extents.x * 2.0f;
        h = half_extents.y * 2.0f;
        d = half_extents.z * 2.0f;

        b -> inv_mass            = 1.0f / mass;
        b -> inv_inertia_local.x = 12.0f / (mass * ((h * h) + (d * d)));
        b -> inv_inertia_local.y = 12.0f / (mass * ((w * w) + (d * d)));
        b -> inv_inertia_local.z = 12.0f / (mass * ((w * w) + (h * h)));

    } else {

        b -> is_kinematic = 1;

    }

    update_body_inertia_and_aabb(b);

    return pw -> body_count++;

}

int phys_add_sphere(PhysWorld *pw,
                    Vec3 pos,
                    float radius,
                    float mass,
                    int tex_id,
                    u32 color) {

    PhysBody   *b;

    if (!pw || pw -> body_count >= PHYS_MAX_BODIES) { return -1; }

    b = &pw -> bodies[pw -> body_count];
    memset(b, 0, sizeof(*b));

    b -> active          = 1;
    b -> shape           = PHYS_SHAPE_SPHERE;
    b -> pos             = pos;
    b -> orient          = quat_identity();
    b -> half_extents    = v3_make(radius, radius, radius);
    b -> radius          = radius;
    b -> mass            = mass;
    b -> restitution     = 0.58f;
    b -> friction        = 0.45f;
    b -> linear_damping  = 0.03f;
    b -> angular_damping = 0.05f;
    b -> tex_id          = tex_id;
    b -> color           = color;
    b -> shader          = SHADER_METAL_GLOSS;

    if (mass > 0.0f) {

        float   inv_i = 2.5f / (mass * radius * radius);

        b -> inv_mass            = 1.0f / mass;
        b -> inv_inertia_local.x = inv_i;
        b -> inv_inertia_local.y = inv_i;
        b -> inv_inertia_local.z = inv_i;

    } else {

        b -> is_kinematic = 1;

    }

    update_body_inertia_and_aabb(b);

    return pw -> body_count++;

}

int phys_add_joint(PhysWorld *pw,
                   int body_a,
                   int body_b,
                   Vec3 local_a,
                   Vec3 local_b,
                   float rest_len,
                   float stiffness,
                   float damping) {

    PhysJoint  *j;

    if (!pw || pw -> joint_count >= PHYS_MAX_JOINTS) { return -1; }

    j               = &pw -> joints[pw -> joint_count];
    j -> active     = 1;
    j -> body_a     = body_a;
    j -> body_b     = body_b;
    j -> local_a    = local_a;
    j -> local_b    = local_b;
    j -> rest_len   = rest_len;
    j -> stiffness  = stiffness;
    j -> damping    = damping;

    return pw -> joint_count++;

}

void phys_wake(PhysBody *b) {

    if (!b) { return; }

    b -> sleeping    = 0;
    b -> sleep_timer = 0.0f;

}

void phys_apply_force(PhysBody *b, Vec3 f) {

    if (!b || !b -> active || b -> is_kinematic) { return; }

    phys_wake(b);
    b -> force = v3_add(b -> force, f);

}

void phys_apply_impulse(PhysBody *b, Vec3 impulse) {

    if (!b || !b -> active || b -> is_kinematic || b -> inv_mass <= 0.0f) { return; }

    phys_wake(b);
    b -> vel = v3_add(b -> vel, v3_scale(impulse, b -> inv_mass));

}

void phys_apply_impulse_at(PhysBody *b, Vec3 impulse, Vec3 world_point) {

    Vec3    r;

    if (!b || !b -> active || b -> is_kinematic || b -> inv_mass <= 0.0f) { return; }

    phys_wake(b);
    r            = v3_sub(world_point, b -> pos);
    b -> vel     = v3_add(b -> vel, v3_scale(impulse, b -> inv_mass));
    b -> ang_vel = v3_add(b -> ang_vel, m3_mul_v3(b -> inv_inertia_world, v3_cross(r, impulse)));

}

int phys_raycast(const PhysWorld *pw,
                 Ray3 ray,
                 float max_t,
                 int *out_body,
                 float *out_t,
                 Vec3 *out_normal) {

    float   best_t = max_t;
    int     best_i = -1;
    Vec3    best_n = v3_make(0.0f, 1.0f, 0.0f);
    int     i;

    if (!pw) { return 0; }

    for (i = 0; i < pw -> body_count; ++i) {

        const PhysBody *b = &pw -> bodies[i];
        float           t;

        if (!b -> active) { continue; }

        if (b -> shape == PHYS_SHAPE_SPHERE) {

            Vec3    oc = v3_sub(ray.origin, b -> pos);
            float   hb = v3_dot(oc, ray.dir);
            float   c  = v3_dot(oc, oc) - (b -> radius * b -> radius);
            float   d  = (hb * hb) - c;

            if (d >= 0.0f) {

                t = -hb - (float)sqrt((double)d);

                if (t >= 0.01f && t < best_t) {

                    Vec3    hit = v3_add(ray.origin, v3_scale(ray.dir, t));

                    best_t = t;
                    best_i = i;
                    best_n = v3_norm(v3_sub(hit, b -> pos));

                }

            }

        } else {

            Vec3    axes[3];
            Vec3    rel;
            Ray3    lray;
            AABB3   lbox;
            float   t_box;

            quat_to_axes(b -> orient, &axes[0], &axes[1], &axes[2]);
            rel           = v3_sub(ray.origin, b -> pos);
            lray.origin.x = v3_dot(rel, axes[0]);
            lray.origin.y = v3_dot(rel, axes[1]);
            lray.origin.z = v3_dot(rel, axes[2]);
            lray.dir.x    = v3_dot(ray.dir, axes[0]);
            lray.dir.y    = v3_dot(ray.dir, axes[1]);
            lray.dir.z    = v3_dot(ray.dir, axes[2]);
            lbox.min      = v3_scale(b -> half_extents, -1.0f);
            lbox.max      = b -> half_extents;

            if (ray_intersect_aabb(lray, lbox, best_t, &t_box) &&
                t_box >= 0.01f &&
                t_box < best_t) {

                Vec3    lp = v3_add(lray.origin, v3_scale(lray.dir, t_box));
                float   dx = phys_absf(phys_absf(lp.x) - b -> half_extents.x);
                float   dy = phys_absf(phys_absf(lp.y) - b -> half_extents.y);
                float   dz = phys_absf(phys_absf(lp.z) - b -> half_extents.z);
                Vec3    ln = v3_make(0.0f, 1.0f, 0.0f);

                if (dx <= dy && dx <= dz)      { ln = v3_make(lp.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f); }
                else if (dy <= dz)             { ln = v3_make(0.0f, lp.y >= 0.0f ? 1.0f : -1.0f, 0.0f); }
                else                           { ln = v3_make(0.0f, 0.0f, lp.z >= 0.0f ? 1.0f : -1.0f); }

                best_t = t_box;
                best_i = i;
                best_n = quat_rotate_vec(b -> orient, ln);

            }

        }

    }

    if (best_i < 0) { return 0; }

    if (out_body)   { *out_body = best_i; }
    if (out_t)      { *out_t = best_t; }
    if (out_normal) { *out_normal = best_n; }

    return 1;

}

void phys_step(PhysWorld *pw, float dt) {

    PhysContact contacts[PHYS_MAX_CONTACTS];
    int         sub;
    float       sdt;
    int         steps;
    int         iters;

    if (!pw || pw -> body_count == 0) { return; }

    if (dt <= 0.0f)   { return; }
    if (dt > 0.0333f) { dt = 0.0333f; }

    steps                 = (pw -> substeps < 1) ? 1 : pw -> substeps;
    iters                 = (pw -> iterations < 1) ? 1 : pw -> iterations;
    sdt                   = dt / (float)steps;
    pw -> active_contacts = 0;

    for (sub = 0; sub < steps; ++sub) {

        int     contact_count = 0;
        int     i;
        int     j;
        int     it;

        for (i = 0; i < pw -> body_count; ++i) {

            PhysBody   *b = &pw -> bodies[i];
            float       ldamp;
            float       adamp;

            if (!b -> active) { continue; }

            if (b -> is_kinematic || b -> inv_mass <= 0.0f) {

                update_body_inertia_and_aabb(b);

                continue;

            }

            if (b -> sleeping && !b -> grabbed) {

                update_body_inertia_and_aabb(b);

                continue;

            }

            if (!b -> grabbed) {

                b -> vel = v3_add(b -> vel, v3_scale(pw -> gravity, sdt));

            }

            b -> vel     = v3_add(b -> vel, v3_scale(b -> force, b -> inv_mass * sdt));
            b -> ang_vel = v3_add(b -> ang_vel,
                                  v3_scale(m3_mul_v3(b -> inv_inertia_world, b -> torque), sdt));

            ldamp = phys_clampf(1.0f - (b -> linear_damping  * sdt), 0.0f, 1.0f);
            adamp = phys_clampf(1.0f - (b -> angular_damping * sdt), 0.0f, 1.0f);

            b -> vel     = v3_clamp_len(v3_scale(b -> vel, ldamp),     40.0f);
            b -> ang_vel = v3_clamp_len(v3_scale(b -> ang_vel, adamp), 18.0f);

            b -> force   = v3_make(0.0f, 0.0f, 0.0f);
            b -> torque  = v3_make(0.0f, 0.0f, 0.0f);

            update_body_inertia_and_aabb(b);

        }

        solve_joints(pw, sdt);

        for (i = 0; i < pw -> body_count; ++i) {

            PhysBody   *a = &pw -> bodies[i];

            if (!a -> active) { continue; }

            if (!a -> sleeping && !a -> is_kinematic) {

                for (j = 0; j < pw -> static_count; ++j) {

                    collide_body_vs_static(a, i, &pw -> statics[j], contacts, &contact_count);

                }

            }

            for (j = i + 1; j < pw -> body_count; ++j) {

                PhysBody   *b = &pw -> bodies[j];

                if (!b -> active) { continue; }

                collide_body_pair(a, i, b, j, contacts, &contact_count);

            }

        }

        for (i = 0; i < contact_count; ++i) {

            PhysBody   *a = &pw -> bodies[contacts[i].body_a];
            PhysBody   *b = (contacts[i].body_b >= 0) ? &pw -> bodies[contacts[i].body_b] : NULL;

            if (a -> sleeping && b && !b -> sleeping && v3_len_sq(b -> vel) > 0.05f) { phys_wake(a); }
            if (b && b -> sleeping && !a -> sleeping && v3_len_sq(a -> vel) > 0.05f) { phys_wake(b); }

        }

        for (it = 0; it < iters; ++it) {

            for (i = 0; i < contact_count; ++i) {

                solve_contact_velocity(pw, &contacts[i]);

            }

        }

        for (i = 0; i < pw -> body_count; ++i) {

            PhysBody   *b = &pw -> bodies[i];

            if (!b -> active || b -> is_kinematic || b -> sleeping) { continue; }

            b -> pos    = v3_add(b -> pos, v3_scale(b -> vel, sdt));
            b -> orient = quat_integrate(b -> orient, b -> ang_vel, sdt);

        }

        for (i = 0; i < contact_count; ++i) {

            solve_contact_position(pw, &contacts[i]);

        }

        for (i = 0; i < pw -> body_count; ++i) {

            PhysBody   *b = &pw -> bodies[i];

            if (!b -> active || b -> is_kinematic || b -> grabbed) {

                if (b -> grabbed) { phys_wake(b); }

                continue;

            }

            if (v3_len_sq(b -> vel) < 0.04f && v3_len_sq(b -> ang_vel) < 0.08f) {

                b -> sleep_timer += sdt;

                if (b -> sleep_timer > 0.45f) {

                    b -> sleeping = 1;
                    b -> vel      = v3_make(0.0f, 0.0f, 0.0f);
                    b -> ang_vel  = v3_make(0.0f, 0.0f, 0.0f);

                }

            } else {

                b -> sleep_timer = 0.0f;

            }

            update_body_inertia_and_aabb(b);

        }

        pw -> active_contacts = contact_count;

    }

}

void phys_interact_player(PhysWorld *pw,
                          Vec3 *p_pos,
                          Vec3 *p_vel,
                          float p_rad,
                          float p_height,
                          int *out_on_ground,
                          float dt) {

    int     i;

    if (!pw || !p_pos || !p_vel) { return; }

    for (i = 0; i < pw -> body_count; ++i) {

        PhysBody   *b = &pw -> bodies[i];
        float       qx;
        float       qz;
        float       dx;
        float       dz;
        float       dsq;
        float       btop;
        float       bbot;

        if (!b -> active || b -> grabbed) { continue; }

        qx  = phys_clampf(p_pos -> x, b -> aabb.min.x, b -> aabb.max.x);
        qz  = phys_clampf(p_pos -> z, b -> aabb.min.z, b -> aabb.max.z);
        dx  = p_pos -> x - qx;
        dz  = p_pos -> z - qz;
        dsq = (dx * dx) + (dz * dz);

        if (dsq >= (p_rad * p_rad)) { continue; }

        btop = b -> aabb.max.y;
        bbot = b -> aabb.min.y;

        if (p_pos -> y >= btop - 0.34f &&
            p_pos -> y <= btop + 0.08f &&
            p_vel -> y <= 0.1f) {

            p_pos -> y  = btop;
            p_pos -> x += b -> vel.x * dt;
            p_pos -> z += b -> vel.z * dt;
            p_vel -> y  = 0.0f;

            if (out_on_ground) { *out_on_ground = 1; }

            if (!b -> is_kinematic && b -> inv_mass > 0.0f) {

                phys_apply_impulse_at(b,
                                      v3_make(0.0f, -1.2f * dt * 10.0f, 0.0f),
                                      v3_make(p_pos -> x, btop, p_pos -> z));

            }

            continue;

        }

        if (p_pos -> y + p_height <= bbot + 0.04f || p_pos -> y >= btop - 0.04f) {

            continue;

        }

        {

            float   dist = (dsq > 0.00001f) ? (float)sqrt((double)dsq) : 0.0f;
            Vec3    push_n;
            float   pen;
            float   vn;

            if (dist > 0.00001f) {

                push_n = v3_make(dx / dist, 0.0f, dz / dist);
                pen    = p_rad - dist;

            } else {

                float   px0 = p_pos -> x - b -> aabb.min.x;
                float   px1 = b -> aabb.max.x - p_pos -> x;
                float   pz0 = p_pos -> z - b -> aabb.min.z;
                float   pz1 = b -> aabb.max.z - p_pos -> z;
                float   best = px0;

                push_n = v3_make(-1.0f, 0.0f, 0.0f);

                if (px1 < best) { best = px1; push_n = v3_make(1.0f, 0.0f, 0.0f); }
                if (pz0 < best) { best = pz0; push_n = v3_make(0.0f, 0.0f, -1.0f); }
                if (pz1 < best) { best = pz1; push_n = v3_make(0.0f, 0.0f, 1.0f); }

                pen = best + p_rad;

            }

            p_pos -> x += push_n.x * pen;
            p_pos -> z += push_n.z * pen;
            vn          = (p_vel -> x * push_n.x) + (p_vel -> z * push_n.z);

            if (!b -> is_kinematic && b -> inv_mass > 0.0f) {

                float   spd  = v3_len(v3_make(p_vel -> x, 0.0f, p_vel -> z));
                Vec3    kick = v3_scale(push_n, -(2.5f + spd));

                phys_apply_impulse_at(b,
                                      v3_scale(kick, dt * 8.0f),
                                      v3_make(qx, b -> pos.y, qz));

            }

            if (vn < 0.0f) {

                p_vel -> x -= push_n.x * vn;
                p_vel -> z -= push_n.z * vn;

            }

        }

    }

}

static void render_obb_body(const PhysBody *b,
                            Framebuffer *fb,
                            ZBuffer *zb,
                            PostBuffer *pb,
                            const Texture *tex,
                            const Material *mat,
                            const DynLight *lights,
                            int light_count,
                            u32 fog_col,
                            Mat4 view,
                            Mat4 proj,
                            const RastConfig *cfg,
                            RastStats *stats) {

    static const int g_faces[6][4] = {

        { 0, 4, 6, 2 },
        { 1, 3, 7, 5 },
        { 4, 5, 7, 6 },
        { 0, 2, 3, 1 },
        { 2, 6, 7, 3 },
        { 0, 1, 5, 4 }

    };

    static const float g_fnorm[6][3] = {

        { -1.0f,  0.0f,  0.0f },
        {  1.0f,  0.0f,  0.0f },
        {  0.0f,  0.0f,  1.0f },
        {  0.0f,  0.0f, -1.0f },
        {  0.0f,  1.0f,  0.0f },
        {  0.0f, -1.0f,  0.0f }

    };

    static const float g_ftan[6][3] = {

        {  0.0f,  0.0f,  1.0f },
        {  0.0f,  0.0f, -1.0f },
        {  1.0f,  0.0f,  0.0f },
        { -1.0f,  0.0f,  0.0f },
        {  1.0f,  0.0f,  0.0f },
        {  1.0f,  0.0f,  0.0f }

    };

    Vec3        axes[3];
    Vec3        corners[8];
    Mat4        ident;
    Lightmap    full_lm;
    u32         lm_px[4];
    int         f;

    quat_to_axes(b -> orient, &axes[0], &axes[1], &axes[2]);
    ident = m4_identity();

    for (f = 0; f < 8; ++f) {

        obb_corner(b -> pos, axes, b -> half_extents, f, &corners[f]);

    }

    lm_px[0]        = PACK_RGB(215, 215, 220);
    lm_px[1]        = PACK_RGB(215, 215, 220);
    lm_px[2]        = PACK_RGB(215, 215, 220);
    lm_px[3]        = PACK_RGB(215, 215, 220);
    full_lm.width   = 2;
    full_lm.height  = 2;
    full_lm.rgb     = lm_px;

    for (f = 0; f < 6; ++f) {

        Vec3        ln = v3_make(g_fnorm[f][0], g_fnorm[f][1], g_fnorm[f][2]);
        Vec3        lt = v3_make(g_ftan[f][0],  g_ftan[f][1],  g_ftan[f][2]);
        Vec3        wn = quat_rotate_vec(b -> orient, ln);
        Vec3        wt = quat_rotate_vec(b -> orient, lt);
        Vec3        wb = v3_cross(wn, wt);
        ShadedVert  sv[4];
        Vec3        v0 = corners[g_faces[f][0]];
        Vec3        v1 = corners[g_faces[f][1]];
        Vec3        v2 = corners[g_faces[f][2]];
        Vec3        v3 = corners[g_faces[f][3]];
        Vec3        c  = v3_cross(v3_sub(v1, v0), v3_sub(v2, v0));

        if (v3_dot(c, wn) < 0.0f) {

            Vec3    tv = v1;

            v1 = v3;
            v3 = tv;

        }

        sv[0].pos = v0; sv[0].u = 0.0f; sv[0].v = 0.0f; sv[0].lu = 0.0f; sv[0].lv = 0.0f; sv[0].ao = 1.0f;
        sv[1].pos = v1; sv[1].u = 1.0f; sv[1].v = 0.0f; sv[1].lu = 1.0f; sv[1].lv = 0.0f; sv[1].ao = 1.0f;
        sv[2].pos = v2; sv[2].u = 1.0f; sv[2].v = 1.0f; sv[2].lu = 1.0f; sv[2].lv = 1.0f; sv[2].ao = 1.0f;
        sv[3].pos = v3; sv[3].u = 0.0f; sv[3].v = 1.0f; sv[3].lu = 0.0f; sv[3].lv = 1.0f; sv[3].ao = 1.0f;

        rast_tri_shaded(fb, zb, pb, tex, &full_lm, mat, wn, wt, wb,
                        lights, light_count, ident, view, proj,
                        sv[0], sv[1], sv[2], fog_col, cfg, stats);

        rast_tri_shaded(fb, zb, pb, tex, &full_lm, mat, wn, wt, wb,
                        lights, light_count, ident, view, proj,
                        sv[0], sv[2], sv[3], fog_col, cfg, stats);

    }

}

static void render_sphere_body(const PhysBody *b,
                               Framebuffer *fb,
                               ZBuffer *zb,
                               PostBuffer *pb,
                               const Texture *tex,
                               const Material *mat,
                               const DynLight *lights,
                               int light_count,
                               u32 fog_col,
                               Mat4 view,
                               Mat4 proj,
                               const RastConfig *cfg,
                               RastStats *stats) {

    int         stacks = 6;
    int         slices = 10;
    int         st;
    int         sl;
    Mat4        ident  = m4_identity();
    Lightmap    full_lm;
    u32         lm_px[4];

    lm_px[0]       = PACK_RGB(225, 225, 230);
    lm_px[1]       = PACK_RGB(225, 225, 230);
    lm_px[2]       = PACK_RGB(225, 225, 230);
    lm_px[3]       = PACK_RGB(225, 225, 230);
    full_lm.width  = 2;
    full_lm.height = 2;
    full_lm.rgb    = lm_px;

    for (st = 0; st < stacks; ++st) {

        float   p0 = (PI * (float)st) / (float)stacks;
        float   p1 = (PI * (float)(st + 1)) / (float)stacks;
        float   sp0 = (float)sin((double)p0);
        float   cp0 = (float)cos((double)p0);
        float   sp1 = (float)sin((double)p1);
        float   cp1 = (float)cos((double)p1);

        for (sl = 0; sl < slices; ++sl) {

            float   t0  = (2.0f * PI * (float)sl) / (float)slices;
            float   t1  = (2.0f * PI * (float)(sl + 1)) / (float)slices;
            Vec3    n00 = v3_make(sp0 * (float)cos((double)t0), cp0, sp0 * (float)sin((double)t0));
            Vec3    n10 = v3_make(sp0 * (float)cos((double)t1), cp0, sp0 * (float)sin((double)t1));
            Vec3    n01 = v3_make(sp1 * (float)cos((double)t0), cp1, sp1 * (float)sin((double)t0));
            Vec3    n11 = v3_make(sp1 * (float)cos((double)t1), cp1, sp1 * (float)sin((double)t1));
            Vec3    w00 = v3_add(b -> pos, v3_scale(quat_rotate_vec(b -> orient, n00), b -> radius));
            Vec3    w10 = v3_add(b -> pos, v3_scale(quat_rotate_vec(b -> orient, n10), b -> radius));
            Vec3    w01 = v3_add(b -> pos, v3_scale(quat_rotate_vec(b -> orient, n01), b -> radius));
            Vec3    w11 = v3_add(b -> pos, v3_scale(quat_rotate_vec(b -> orient, n11), b -> radius));
            Vec3    avg = v3_norm(v3_add(v3_add(v3_sub(w00, b -> pos), v3_sub(w11, b -> pos)),
                                         v3_add(v3_sub(w10, b -> pos), v3_sub(w01, b -> pos))));
            Vec3    wt  = v3_norm(v3_cross(avg, v3_make(0.0f, 1.0f, 0.01f)));
            Vec3    wb  = v3_cross(avg, wt);
            ShadedVert  s0;
            ShadedVert  s1;
            ShadedVert  s2;
            ShadedVert  s3;

            s0.pos = w00; s0.u = (float)sl / (float)slices;       s0.v = (float)st / (float)stacks;       s0.lu = 0.0f; s0.lv = 0.0f; s0.ao = 1.0f;
            s1.pos = w10; s1.u = (float)(sl + 1) / (float)slices; s1.v = (float)st / (float)stacks;       s1.lu = 1.0f; s1.lv = 0.0f; s1.ao = 1.0f;
            s2.pos = w11; s2.u = (float)(sl + 1) / (float)slices; s2.v = (float)(st + 1) / (float)stacks; s2.lu = 1.0f; s2.lv = 1.0f; s2.ao = 1.0f;
            s3.pos = w01; s3.u = (float)sl / (float)slices;       s3.v = (float)(st + 1) / (float)stacks; s3.lu = 0.0f; s3.lv = 1.0f; s3.ao = 1.0f;

            if (st > 0) {

                Vec3    c = v3_cross(v3_sub(s1.pos, s0.pos), v3_sub(s2.pos, s0.pos));

                if (v3_dot(c, avg) >= 0.0f) {

                    rast_tri_shaded(fb, zb, pb, tex, &full_lm, mat, avg, wt, wb,
                                    lights, light_count, ident, view, proj,
                                    s0, s1, s2, fog_col, cfg, stats);

                } else {

                    rast_tri_shaded(fb, zb, pb, tex, &full_lm, mat, avg, wt, wb,
                                    lights, light_count, ident, view, proj,
                                    s0, s2, s1, fog_col, cfg, stats);

                }

            }

            if (st + 1 < stacks) {

                Vec3    c = v3_cross(v3_sub(s2.pos, s0.pos), v3_sub(s3.pos, s0.pos));

                if (v3_dot(c, avg) >= 0.0f) {

                    rast_tri_shaded(fb, zb, pb, tex, &full_lm, mat, avg, wt, wb,
                                    lights, light_count, ident, view, proj,
                                    s0, s2, s3, fog_col, cfg, stats);

                } else {

                    rast_tri_shaded(fb, zb, pb, tex, &full_lm, mat, avg, wt, wb,
                                    lights, light_count, ident, view, proj,
                                    s0, s3, s2, fog_col, cfg, stats);

                }

            }

        }

    }

}

void phys_render(const PhysWorld *pw,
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
                 RastStats *stats) {

    int     i;

    if (!pw || !fb || !zb) { return; }

    for (i = 0; i < pw -> body_count; ++i) {

        const PhysBody *b   = &pw -> bodies[i];
        const Texture  *tex = NULL;
        Material        mat;
        int             tid;

        if (!b -> active) { continue; }

        if (frustum && !frustum_test_aabb(frustum, b -> aabb)) { continue; }

        tid = b -> tex_id;

        if (tid < 0 || tid >= tex_count) { tid = 0; }

        if (textures && tex_count > 0) { tex = textures[tid]; }

        mat      = shader_default_material(b -> shader);
        mat.tint = b -> color ? b -> color : PACK_RGB(255, 255, 255);

        if (!tex || !tex -> pixels) { continue; }

        if (b -> shape == PHYS_SHAPE_SPHERE) {

            render_sphere_body(b, fb, zb, pb, tex, &mat, lights, light_count,
                               fog_col, view, proj, cfg, stats);

        } else {

            render_obb_body(b, fb, zb, pb, tex, &mat, lights, light_count,
                            fog_col, view, proj, cfg, stats);

        }

    }

}
