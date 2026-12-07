/*
 * 2D shape fill geometry (tier 1): rectangles, circles, and simple concave
 * polygons. All geometry is generated here in frame space and handed to the
 * display list as one flat-colored triangle batch; there is no shape
 * resource, shader, or pipeline.
 */
#include "render/render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define EFX_SHAPE_POINT_MAX 4096
#define EFX_SHAPE_SEGMENT_MIN 3
#define EFX_SHAPE_SEGMENT_MAX 4096
#define EFX_SHAPE_EPS 1e-6f

static int finite3(float a, float b, float c) {
    return isfinite(a) && isfinite(b) && isfinite(c);
}

static int color_valid(const float color[4]) {
    if (!color) {
        return 1;
    }
    for (int i = 0; i < 4; i++) {
        if (!isfinite(color[i])) {
            return 0;
        }
    }
    return 1;
}

static int transform_valid(float rotation_deg, float scale, float ox, float oy) {
    return finite3(rotation_deg, scale, ox) && isfinite(oy) && scale > 0.0f;
}

static void apply_affine(const efx_affine *m, float x, float y, float *ox,
                         float *oy) {
    *ox = m->a * x + m->c * y + m->tx;
    *oy = m->b * x + m->d * y + m->ty;
}

int efx_render_shape_rect(float x, float y, float w, float h,
                          const float color[4], float rotation_deg,
                          float scale, float origin_x, float origin_y,
                          int has_origin, int blend_override) {
    if (!finite3(x, y, w) || !isfinite(h) || !color_valid(color) ||
        !transform_valid(rotation_deg, scale, origin_x, origin_y)) {
        return EFX_RENDER_ERR_ARG;
    }
    if (w <= 0.0f || h <= 0.0f) {
        return EFX_RENDER_OK;
    }
    float ox = has_origin ? origin_x : w * 0.5f;
    float oy = has_origin ? origin_y : h * 0.5f;
    efx_affine m = efx_quad_matrix(x, y, ox, oy, rotation_deg, scale);
    const float local[12] = {
        0, 0, w, 0, w, h,
        0, 0, w, h, 0, h,
    };
    float xy[12];
    for (int i = 0; i < 6; i++) {
        apply_affine(&m, local[i * 2], local[i * 2 + 1], &xy[i * 2],
                     &xy[i * 2 + 1]);
    }
    return efx_render_shape_triangles(xy, 6, color, 0, blend_override);
}

int efx_render_shape_circle(float x, float y, float radius, int segments,
                            const float color[4], float rotation_deg,
                            float scale, float origin_x, float origin_y,
                            int has_origin, int blend_override) {
    if (!isfinite(x) || !isfinite(y) || !isfinite(radius) ||
        !color_valid(color) ||
        !transform_valid(rotation_deg, scale, origin_x, origin_y)) {
        return EFX_RENDER_ERR_ARG;
    }
    if (segments < EFX_SHAPE_SEGMENT_MIN ||
        segments > EFX_SHAPE_SEGMENT_MAX || radius <= 0.0f) {
        return segments < EFX_SHAPE_SEGMENT_MIN ||
                       segments > EFX_SHAPE_SEGMENT_MAX
                   ? EFX_RENDER_ERR_ARG
                   : EFX_RENDER_OK;
    }
    float *xy = malloc((size_t)segments * 6 * sizeof(float));
    if (!xy) {
        return EFX_RENDER_ERR_NOMEM;
    }
    float ox = has_origin ? origin_x : 0.0f;
    float oy = has_origin ? origin_y : 0.0f;
    efx_affine m = efx_quad_matrix(x, y, ox, oy, rotation_deg, scale);
    float step = (float)(2.0 * M_PI) / (float)segments;
    for (int i = 0; i < segments; i++) {
        float a0 = step * (float)i;
        float a1 = step * (float)(i + 1);
        float x0 = cosf(a0) * radius;
        float y0 = sinf(a0) * radius;
        float x1 = cosf(a1) * radius;
        float y1 = sinf(a1) * radius;
        float *t = &xy[(size_t)i * 6];
        apply_affine(&m, 0.0f, 0.0f, &t[0], &t[1]);
        apply_affine(&m, x0, y0, &t[2], &t[3]);
        apply_affine(&m, x1, y1, &t[4], &t[5]);
    }
    int rc = efx_render_shape_triangles(xy, segments * 3, color, 0,
                                        blend_override);
    free(xy);
    return rc;
}

/* 2x signed triangle area; positive for a CCW turn in math coords */
static float tri_cross(const float *pts, int a, int b, int c) {
    float ax = pts[a * 2], ay = pts[a * 2 + 1];
    float bx = pts[b * 2], by = pts[b * 2 + 1];
    float cx = pts[c * 2], cy = pts[c * 2 + 1];
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

static int point_in_tri(const float *pts, int p, int a, int b, int c) {
    float d1 = tri_cross(pts, a, b, p);
    float d2 = tri_cross(pts, b, c, p);
    float d3 = tri_cross(pts, c, a, p);
    return d1 >= -EFX_SHAPE_EPS && d2 >= -EFX_SHAPE_EPS &&
           d3 >= -EFX_SHAPE_EPS;
}

int efx_render_shape_polygon(const float *points, int point_count,
                             const float color[4], float rotation_deg,
                             float scale, float origin_x, float origin_y,
                             int has_origin, int blend_override) {
    if (!points || point_count < 3 || point_count > EFX_SHAPE_POINT_MAX ||
        !color_valid(color) ||
        !transform_valid(rotation_deg, scale, origin_x, origin_y)) {
        return EFX_RENDER_ERR_ARG;
    }
    for (int i = 0; i < point_count * 2; i++) {
        if (!isfinite(points[i])) {
            return EFX_RENDER_ERR_ARG;
        }
    }

    /* drop consecutive duplicates and a repeated closing point */
    float *pts = malloc((size_t)point_count * 2 * sizeof(float));
    int *prev = malloc((size_t)point_count * sizeof(int));
    int *next = malloc((size_t)point_count * sizeof(int));
    float *out = malloc((size_t)point_count * 6 * sizeof(float));
    if (!pts || !prev || !next || !out) {
        free(pts);
        free(prev);
        free(next);
        free(out);
        return EFX_RENDER_ERR_NOMEM;
    }
    int n = 0;
    for (int i = 0; i < point_count; i++) {
        float x = points[i * 2], y = points[i * 2 + 1];
        if (n > 0 && fabsf(x - pts[(n - 1) * 2]) < EFX_SHAPE_EPS &&
            fabsf(y - pts[(n - 1) * 2 + 1]) < EFX_SHAPE_EPS) {
            continue;
        }
        pts[n * 2] = x;
        pts[n * 2 + 1] = y;
        n++;
    }
    if (n > 2 && fabsf(pts[0] - pts[(n - 1) * 2]) < EFX_SHAPE_EPS &&
        fabsf(pts[1] - pts[(n - 1) * 2 + 1]) < EFX_SHAPE_EPS) {
        n--;
    }
    if (n < 3) {
        free(pts);
        free(prev);
        free(next);
        free(out);
        return EFX_RENDER_OK;
    }

    float area2 = 0.0f;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        area2 += pts[i * 2] * pts[j * 2 + 1] -
                 pts[j * 2] * pts[i * 2 + 1];
    }
    if (fabsf(area2) < EFX_SHAPE_EPS) {
        free(pts);
        free(prev);
        free(next);
        free(out);
        return EFX_RENDER_OK;
    }
    if (area2 < 0.0f) {
        for (int i = 0, j = n - 1; i < j; i++, j--) {
            float tx = pts[i * 2], ty = pts[i * 2 + 1];
            pts[i * 2] = pts[j * 2];
            pts[i * 2 + 1] = pts[j * 2 + 1];
            pts[j * 2] = tx;
            pts[j * 2 + 1] = ty;
        }
    }

    /* Remove collinear vertices before building the ear list. Keeping them
     * makes the "point on an ear edge" test compiler- and coordinate-
     * dependent; a collinear vertex is redundant for a simple polygon and
     * can be dropped without changing the filled region. */
    int changed = 1;
    while (n >= 3 && changed) {
        changed = 0;
        for (int i = 0; i < n; i++) {
            int p = (i + n - 1) % n;
            int q = (i + 1) % n;
            float cross = tri_cross(pts, p, i, q);
            float ax = pts[i * 2] - pts[p * 2];
            float ay = pts[i * 2 + 1] - pts[p * 2 + 1];
            float bx = pts[q * 2] - pts[p * 2];
            float by = pts[q * 2 + 1] - pts[p * 2 + 1];
            float span = fabsf(ax * by) + fabsf(ay * bx) + 1.0f;
            if (fabsf(cross) <= 1e-6f * span) {
                memmove(&pts[i * 2], &pts[(i + 1) * 2],
                        (size_t)(n - i - 1) * 2 * sizeof(float));
                n--;
                changed = 1;
                break;
            }
        }
    }
    if (n < 3) {
        free(pts);
        free(prev);
        free(next);
        free(out);
        return EFX_RENDER_OK;
    }

    float minx = pts[0], miny = pts[1], maxx = pts[0], maxy = pts[1];
    for (int i = 1; i < n; i++) {
        if (pts[i * 2] < minx) minx = pts[i * 2];
        if (pts[i * 2] > maxx) maxx = pts[i * 2];
        if (pts[i * 2 + 1] < miny) miny = pts[i * 2 + 1];
        if (pts[i * 2 + 1] > maxy) maxy = pts[i * 2 + 1];
    }
    float cx = (minx + maxx) * 0.5f;
    float cy = (miny + maxy) * 0.5f;
    for (int i = 0; i < n; i++) {
        pts[i * 2] -= cx;
        pts[i * 2 + 1] -= cy;
    }

    for (int i = 0; i < n; i++) {
        prev[i] = (i + n - 1) % n;
        next[i] = (i + 1) % n;
    }
    int remaining = n;
    int cur = 0;
    int guard = 0;
    int out_count = 0; /* float count */
    while (remaining > 3 && guard <= n * n) {
        int p = prev[cur];
        int q = next[cur];
        float cross = tri_cross(pts, p, cur, q);
        if (cross <= EFX_SHAPE_EPS) {
            if (fabsf(cross) <= EFX_SHAPE_EPS) {
                /* collinear: drop the vertex, no triangle */
                next[p] = q;
                prev[q] = p;
                remaining--;
                cur = q;
                guard = 0;
                continue;
            }
            cur = q;
            guard++;
            continue;
        }
        int blocked = 0;
        for (int j = next[q]; j != p; j = next[j]) {
            if (j == cur || j == p || j == q) {
                continue;
            }
            if (point_in_tri(pts, j, p, cur, q)) {
                blocked = 1;
                break;
            }
        }
        if (blocked) {
            cur = q;
            guard++;
            continue;
        }
        float *t = &out[out_count];
        memcpy(&t[0], &pts[p * 2], 2 * sizeof(float));
        memcpy(&t[2], &pts[cur * 2], 2 * sizeof(float));
        memcpy(&t[4], &pts[q * 2], 2 * sizeof(float));
        out_count += 6;
        next[p] = q;
        prev[q] = p;
        remaining--;
        cur = q;
        guard = 0;
    }
    if (remaining == 3 && guard <= n * n) {
        int p = prev[cur];
        int q = next[cur];
        if (tri_cross(pts, p, cur, q) > EFX_SHAPE_EPS) {
            float *t = &out[out_count];
            memcpy(&t[0], &pts[p * 2], 2 * sizeof(float));
            memcpy(&t[2], &pts[cur * 2], 2 * sizeof(float));
            memcpy(&t[4], &pts[q * 2], 2 * sizeof(float));
            out_count += 6;
        }
    }

    int rc = EFX_RENDER_OK;
    if (out_count > 0) {
        float ox = has_origin ? origin_x : 0.0f;
        float oy = has_origin ? origin_y : 0.0f;
        efx_affine m = efx_quad_matrix(cx, cy, ox, oy, rotation_deg, scale);
        for (int i = 0; i < out_count; i += 2) {
            float tx, ty;
            apply_affine(&m, out[i], out[i + 1], &tx, &ty);
            out[i] = tx;
            out[i + 1] = ty;
        }
        rc = efx_render_shape_triangles(out, out_count / 2, color, 0,
                                        blend_override);
    } else if (remaining > 3) {
        fprintf(stderr, "shape polygon no ear: n=%d remaining=%d guard=%d\n",
                n, remaining, guard);
        for (int i = 0; i < n; i++) {
            fprintf(stderr, "  p[%d]=(%f,%f)\n", i, pts[i * 2],
                    pts[i * 2 + 1]);
        }
        rc = EFX_RENDER_ERR_ARG; /* no ear: self-intersecting/degenerate input */
    }
    free(pts);
    free(prev);
    free(next);
    free(out);
    return rc;
}
