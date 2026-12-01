#include "render/render_shadow.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SHADOW_DEG2RAD (float)(M_PI / 180.0)

static int finite3(const float v[3]) {
    return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]);
}

static void vec3_cross(float out[3], const float a[3], const float b[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static void mat4_identity(float m[16]) {
    memset(m, 0, sizeof(float) * 16);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static int normalize3(float out[3], const float v[3]);

/* out = a * b (column-major; b applies to the vector first) */
static void mat4_mul(float out[16], const float a[16], const float b[16]) {
    float r[16];
    for (int c = 0; c < 4; c++) {
        for (int row = 0; row < 4; row++) {
            float sum = 0.0f;
            for (int k = 0; k < 4; k++) {
                sum += a[k * 4 + row] * b[c * 4 + k];
            }
            r[c * 4 + row] = sum;
        }
    }
    memcpy(out, r, sizeof(r));
}

/* GL-convention right-handed look-at (matches efx_math_look_at/GLM). */
static void mat4_look_at_rh(float out[16], const float eye[3],
                            const float center[3], const float up[3]) {
    float f[3] = {center[0] - eye[0], center[1] - eye[1],
                  center[2] - eye[2]};
    if (!normalize3(f, f)) {
        mat4_identity(out);
        return;
    }
    float s[3];
    vec3_cross(s, f, up);
    if (!normalize3(s, s)) {
        mat4_identity(out);
        return;
    }
    float u[3];
    vec3_cross(u, s, f);
    /* row0 = s, row1 = u, row2 = -f, translation in the last column */
    out[0] = s[0];
    out[1] = u[0];
    out[2] = -f[0];
    out[3] = 0.0f;
    out[4] = s[1];
    out[5] = u[1];
    out[6] = -f[1];
    out[7] = 0.0f;
    out[8] = s[2];
    out[9] = u[2];
    out[10] = -f[2];
    out[11] = 0.0f;
    out[12] = -(s[0] * eye[0] + s[1] * eye[1] + s[2] * eye[2]);
    out[13] = -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]);
    out[14] = f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2];
    out[15] = 1.0f;
}

/* GL-convention orthographic projection with z in [-1,1] (GLM orthoRH_NO). */
static void mat4_ortho_rh_no(float out[16], float width, float height,
                             float near_z, float far_z) {
    memset(out, 0, sizeof(float) * 16);
    out[0] = 2.0f / width;
    out[5] = 2.0f / height;
    out[10] = -2.0f / (far_z - near_z);
    out[14] = -(far_z + near_z) / (far_z - near_z);
    out[15] = 1.0f;
}

static int normalize3(float out[3], const float v[3]) {
    float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!(len > 1e-8f) || !isfinite(len)) {
        return 0;
    }
    out[0] = v[0] / len;
    out[1] = v[1] / len;
    out[2] = v[2] / len;
    return 1;
}

/* right = normalize(cross(forward, world_up)); up = cross(right, forward) —
 * the same basis efx_math_look_at uses. A vertical forward borrows +Z as the
 * world up so the fit never degenerates. */
static int make_basis(const float forward[3], float right[3], float up[3]) {
    float world_up[3] = {0.0f, 1.0f, 0.0f};
    if (fabsf(forward[1]) > 0.999f) {
        world_up[0] = 0.0f;
        world_up[1] = 0.0f;
        world_up[2] = 1.0f;
    }
    vec3_cross(right, forward, world_up);
    if (!normalize3(right, right)) {
        return 0;
    }
    vec3_cross(up, right, forward);
    return normalize3(up, up);
}

static int camera_basis(const efx_camera3d *cam, float forward[3],
                        float right[3], float up[3]) {
    float f[3] = {cam->target[0] - cam->pos[0],
                  cam->target[1] - cam->pos[1],
                  cam->target[2] - cam->pos[2]};
    if (!normalize3(forward, f)) {
        return 0;
    }
    return make_basis(forward, right, up);
}

int efx_shadow_world_bounds(const float model[16], const float bmin[3],
                            const float bmax[3], float out_min[3],
                            float out_max[3]) {
    float wmn[3] = {INFINITY, INFINITY, INFINITY};
    float wmx[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (int i = 0; i < 8; i++) {
        float c[3] = {(i & 1) ? bmax[0] : bmin[0],
                      (i & 2) ? bmax[1] : bmin[1],
                      (i & 4) ? bmax[2] : bmin[2]};
        float w = model[3] * c[0] + model[7] * c[1] + model[11] * c[2] +
                  model[15];
        if (w > -1e-6f && w < 1e-6f) {
            return 0;
        }
        float p[3] = {
            (model[0] * c[0] + model[4] * c[1] + model[8] * c[2] +
             model[12]) / w,
            (model[1] * c[0] + model[5] * c[1] + model[9] * c[2] +
             model[13]) / w,
            (model[2] * c[0] + model[6] * c[1] + model[10] * c[2] +
             model[14]) / w,
        };
        for (int k = 0; k < 3; k++) {
            if (!isfinite(p[k])) {
                return 0;
            }
            if (p[k] < wmn[k]) wmn[k] = p[k];
            if (p[k] > wmx[k]) wmx[k] = p[k];
        }
    }
    memcpy(out_min, wmn, sizeof(wmn));
    memcpy(out_max, wmx, sizeof(wmx));
    return 1;
}

int efx_shadow_transform_point(const float m[16], const float p[3],
                               float out_uvz[3]) {
    float x = p[0], y = p[1], z = p[2];
    float cx = m[0] * x + m[4] * y + m[8] * z + m[12];
    float cy = m[1] * x + m[5] * y + m[9] * z + m[13];
    float cz = m[2] * x + m[6] * y + m[10] * z + m[14];
    float cw = m[3] * x + m[7] * y + m[11] * z + m[15];
    if (cw > -1e-6f && cw < 1e-6f) {
        return 0;
    }
    out_uvz[0] = cx / cw;
    out_uvz[1] = cy / cw;
    out_uvz[2] = cz / cw;
    return finite3(out_uvz);
}

int efx_shadow_fit_camera(const efx_camera3d *cam, float aspect,
                          const float light_dir[3],
                          const efx_shadow_bounds *casters, int caster_count,
                          float max_distance, int map_size, int depth_remap,
                          int rt_flip, efx_shadow_fit *out) {
    if (!cam || !light_dir || !out || map_size < 1 ||
        !(max_distance > 0.0f) || !isfinite(max_distance)) {
        return 0;
    }
    if (!(cam->fov > 0.0f) || !isfinite(cam->fov) ||
        !(cam->near_z >= 0.0f) || !isfinite(cam->near_z) ||
        !(cam->far_z > cam->near_z) || !isfinite(cam->far_z) ||
        !(aspect > 0.0f) || !isfinite(aspect) || !finite3(light_dir) ||
        !finite3(cam->pos) || !finite3(cam->target)) {
        return 0;
    }
    float shadow_far = cam->far_z < max_distance ? cam->far_z : max_distance;
    if (!(shadow_far > cam->near_z)) {
        return 0;
    }

    float cf[3], cr[3], cu[3];
    if (!camera_basis(cam, cf, cr, cu)) {
        return 0;
    }
    float lf[3], lr[3], lu[3];
    if (!normalize3(lf, light_dir) || !make_basis(lf, lr, lu)) {
        return 0;
    }
    (void)lr; /* right is needed by make_basis but not by the fit */

    float t = tanf(cam->fov * SHADOW_DEG2RAD * 0.5f);
    if (!(t > 0.0f) || !isfinite(t)) {
        return 0;
    }

    float corners[8][3];
    for (int i = 0; i < 8; i++) {
        float d = (i & 4) ? shadow_far : cam->near_z;
        float hh = t * d;
        float hw = hh * aspect;
        float sx = (i & 1) ? 1.0f : -1.0f;
        float sy = (i & 2) ? 1.0f : -1.0f;
        float c[3] = {
            cam->pos[0] + cf[0] * d + cr[0] * (sx * hw) + cu[0] * (sy * hh),
            cam->pos[1] + cf[1] * d + cr[1] * (sx * hw) + cu[1] * (sy * hh),
            cam->pos[2] + cf[2] * d + cr[2] * (sx * hw) + cu[2] * (sy * hh),
        };
        memcpy(corners[i], c, sizeof(c));
    }

    /* Rotation-only light view: eye at the origin looking along the light's
     * travel direction. z_view = -dot(p, dir), so distance-along-light is -z. */
    float eye[3] = {0.0f, 0.0f, 0.0f};
    float light_view[16];
    mat4_look_at_rh(light_view, eye, lf, lu);

    float minx = INFINITY, maxx = -INFINITY;
    float miny = INFINITY, maxy = -INFINITY;
    float min_t = INFINITY, max_t = -INFINITY;
    float center[3] = {0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 8; i++) {
        float p[3];
        if (!efx_shadow_transform_point(light_view, corners[i], p)) {
            return 0;
        }
        if (p[0] < minx) minx = p[0];
        if (p[0] > maxx) maxx = p[0];
        if (p[1] < miny) miny = p[1];
        if (p[1] > maxy) maxy = p[1];
        float dist = -p[2];
        if (dist < min_t) min_t = dist;
        if (dist > max_t) max_t = dist;
        for (int k = 0; k < 3; k++) {
            center[k] += corners[i][k] * 0.125f;
        }
    }

    for (int i = 0; i < caster_count; i++) {
        const efx_shadow_bounds *b = &casters[i];
        if (!finite3(b->min) || !finite3(b->max)) {
            continue;
        }
        for (int k = 0; k < 8; k++) {
            float c[3] = {(k & 1) ? b->max[0] : b->min[0],
                          (k & 2) ? b->max[1] : b->min[1],
                          (k & 4) ? b->max[2] : b->min[2]};
            float p[3];
            if (!efx_shadow_transform_point(light_view, c, p)) {
                continue;
            }
            float dist = -p[2];
            if (dist < min_t) min_t = dist;
            if (dist > max_t) max_t = dist;
        }
    }

    float span_x = maxx - minx;
    float span_y = maxy - miny;
    float extent = span_x > span_y ? span_x : span_y;
    if (!(extent > 1e-4f) || !isfinite(extent)) {
        extent = 1.0f;
    }
    /* one percent margin, then round the extent up to a whole texel so the
       box stays square and texel dimensions are stable */
    float texel = extent / (float)map_size;
    extent = ceilf((extent * 1.02f) / texel) * texel;
    texel = extent / (float)map_size;

    float cx = 0.5f * (minx + maxx);
    float cy = 0.5f * (miny + maxy);
    cx = floorf(cx / texel + 0.5f) * texel;
    cy = floorf(cy / texel + 0.5f) * texel;

    float span_t = max_t - min_t;
    if (!(span_t > 1e-4f) || !isfinite(span_t)) {
        span_t = 1.0f;
    }
    float margin = extent * 0.01f;
    if (!(margin > 1.0f)) {
        margin = 1.0f;
    }
    /* Keep the nearest/farthest recorded points strictly inside the clip
       range; the boundary itself is where rasterization rounding bites. */
    float near_z = margin * 0.5f;
    float far_z = span_t + margin * 2.0f;
    float z_shift = min_t - margin;

    float proj[16], trans[16], view[16], l[16];
    mat4_ortho_rh_no(proj, extent, extent, near_z, far_z);
    mat4_identity(trans);
    trans[12] = -cx;
    trans[13] = -cy;
    trans[14] = z_shift;
    mat4_mul(view, trans, light_view);
    mat4_mul(l, proj, view);

    memset(out, 0, sizeof(*out));
    memcpy(out->raster, l, sizeof(l));
    if (depth_remap) {
        /* row2 <- 0.5*row2 + 0.5*row3 (ADR 0025), all four columns */
        for (int c = 0; c < 4; c++) {
            out->raster[c * 4 + 2] =
                0.5f * out->raster[c * 4 + 2] +
                0.5f * out->raster[c * 4 + 3];
        }
    }
    if (rt_flip) {
        for (int c = 0; c < 4; c++) {
            out->raster[c * 4 + 1] = -out->raster[c * 4 + 1];
        }
    }

    /* world -> uvz: x/y/z in [0,1], y flipped for the top-left image
       convention. The raster-side folds above make this matrix agree on
       every backend. */
    float bias[16];
    memset(bias, 0, sizeof(bias));
    bias[0] = 0.5f;
    bias[5] = -0.5f;
    bias[10] = 0.5f;
    bias[15] = 1.0f;
    bias[12] = 0.5f;
    bias[13] = 0.5f;
    bias[14] = 0.5f;
    mat4_mul(out->lookup, bias, l);

    out->texel_world = texel;
    out->normal_bias = texel * 1.5f;
    out->depth_bias = 2.0f * texel / span_t;
    if (!(out->depth_bias > 1e-6f)) {
        out->depth_bias = 1e-6f;
    }
    if (out->depth_bias > 0.05f) {
        out->depth_bias = 0.05f;
    }
    out->extent = extent;
    out->light_center[0] = cx;
    out->light_center[1] = cy;
    memcpy(out->center, center, sizeof(center));
    return 1;
}
