/*
 * 2D stroke geometry (tier 2): one deterministic miter tessellator shared by
 * every line-mode shape and by drawLine. The miter/inner-bevel rules follow
 * NanoVG's proven expand-stroke model (ADR 0075), implemented in-house; the
 * emitted triangles join the tier-1 flat-colored triangle batch, so there is
 * no new resource, shader, or pipeline.
 */
#include "render/render.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define EFX_STROKE_EPS 1e-6f
#define EFX_STROKE_POINT_MAX 4096
#define EFX_STROKE_SEGMENT_MIN 3
#define EFX_STROKE_SEGMENT_MAX 4096

/* join flags, matching the reference model */
#define EFX_STROKE_PT_CORNER 0x01
#define EFX_STROKE_PT_LEFT 0x02
#define EFX_STROKE_PT_BEVEL 0x04
#define EFX_STROKE_PT_INNERBEVEL 0x08

typedef struct efx_stroke_point {
    float x, y;
    float dx, dy;   /* outgoing unit direction */
    float len;      /* outgoing segment length (0 for an open path's last) */
    float dmx, dmy; /* miter offset multiplier */
    unsigned char flags;
} efx_stroke_point;

/* ------------------------------------------------------------- validation */

static int stroke_style_valid(const efx_stroke_style *s) {
    if (!s) {
        return 0;
    }
    if (!isfinite(s->width) || !isfinite(s->miter_limit)) {
        return 0;
    }
    if (s->miter_limit < 1.0f) {
        return 0;
    }
    if (s->join != EFX_STROKE_JOIN_MITER && s->join != EFX_STROKE_JOIN_BEVEL) {
        return 0;
    }
    if (s->cap != EFX_STROKE_CAP_BUTT && s->cap != EFX_STROKE_CAP_SQUARE) {
        return 0;
    }
    return 1;
}

static int stroke_transform_valid(float rotation_deg, float scale, float ox,
                                  float oy) {
    return isfinite(rotation_deg) && isfinite(scale) && isfinite(ox) &&
           isfinite(oy) && scale > 0.0f;
}

static int stroke_color_valid(const float color[4]) {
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

static int points_finite(const float *points, int count) {
    if (!points || count < 0 || count > EFX_STROKE_POINT_MAX) {
        return 0;
    }
    for (int i = 0; i < count * 2; i++) {
        if (!isfinite(points[i])) {
            return 0;
        }
    }
    return 1;
}

/* -------------------------------------------------------- triangle builder */

typedef struct efx_stroke_builder {
    float *xy;             /* triangle vertices, x/y pairs */
    int count;             /* float count */
    int cap;               /* float capacity */
    const efx_affine *m;   /* local -> frame, or NULL for frame-space points */
    /* strip state: the previous two strip vertices */
    float ax, ay, bx, by;
    int have;
    /* first strip pair, for closing a closed path */
    float fx0, fy0, fx1, fy1;
    int have_first;
    int oom;
} efx_stroke_builder;

static void sb_raw(efx_stroke_builder *b, float x, float y) {
    if (b->oom) {
        return;
    }
    if (b->m) {
        float tx, ty;
        tx = b->m->a * x + b->m->c * y + b->m->tx;
        ty = b->m->b * x + b->m->d * y + b->m->ty;
        x = tx;
        y = ty;
    }
    if (b->count + 2 > b->cap) {
        int cap = b->cap ? b->cap + b->cap / 2 : 256;
        if (cap < b->count + 2) {
            cap = b->count + 2;
        }
        float *grown = realloc(b->xy, (size_t)cap * sizeof(float));
        if (!grown) {
            b->oom = 1;
            return;
        }
        b->xy = grown;
        b->cap = cap;
    }
    b->xy[b->count++] = x;
    b->xy[b->count++] = y;
}

static void sb_tri(efx_stroke_builder *b, float x0, float y0, float x1, float y1,
                   float x2, float y2) {
    sb_raw(b, x0, y0);
    sb_raw(b, x1, y1);
    sb_raw(b, x2, y2);
}

/* add one triangle-strip vertex; every vertex after the first two closes the
 * previous strip triangle, exactly like the GPU strip conversion */
static void sb_strip(efx_stroke_builder *b, float x, float y) {
    if (b->oom) {
        return;
    }
    if (b->have == 0) {
        b->ax = x;
        b->ay = y;
        b->have = 1;
    } else if (b->have == 1) {
        b->bx = x;
        b->by = y;
        b->have = 2;
        b->fx0 = b->ax;
        b->fy0 = b->ay;
        b->fx1 = b->bx;
        b->fy1 = b->by;
        b->have_first = 1;
    } else {
        sb_tri(b, b->ax, b->ay, b->bx, b->by, x, y);
        b->ax = b->bx;
        b->ay = b->by;
        b->bx = x;
        b->by = y;
    }
}

/* -------------------------------------------------------------- path prep */

static void reverse_points(efx_stroke_point *pts, int n) {
    for (int i = 0, j = n - 1; i < j; i++, j--) {
        efx_stroke_point t = pts[i];
        pts[i] = pts[j];
        pts[j] = t;
    }
}

static int prepare_path(const float *points, int count, int closed,
                        efx_stroke_point **out_points, int *out_count) {
    *out_points = NULL;
    *out_count = 0;
    if (!points_finite(points, count) || count < 2) {
        return EFX_RENDER_ERR_ARG;
    }
    efx_stroke_point *pts =
        malloc((size_t)count * sizeof(efx_stroke_point));
    if (!pts) {
        return EFX_RENDER_ERR_NOMEM;
    }
    int n = 0;
    for (int i = 0; i < count; i++) {
        float x = points[i * 2], y = points[i * 2 + 1];
        if (n > 0 && fabsf(x - pts[n - 1].x) < EFX_STROKE_EPS &&
            fabsf(y - pts[n - 1].y) < EFX_STROKE_EPS) {
            continue;
        }
        memset(&pts[n], 0, sizeof(pts[n]));
        pts[n].x = x;
        pts[n].y = y;
        pts[n].flags = EFX_STROKE_PT_CORNER;
        n++;
    }
    /* a repeated closing point is dropped for closed outlines and for open
     * polylines: drawLine never closes the path, so the extra endpoint is
     * just a duplicate of the start */
    if (n > 2 && fabsf(pts[0].x - pts[n - 1].x) < EFX_STROKE_EPS &&
        fabsf(pts[0].y - pts[n - 1].y) < EFX_STROKE_EPS) {
        n--;
    }
    if (closed) {
        if (n < 3) {
            free(pts);
            return EFX_RENDER_OK;
        }
        float area2 = 0.0f;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            area2 += pts[i].x * pts[j].y - pts[j].x * pts[i].y;
        }
        if (fabsf(area2) < EFX_STROKE_EPS) {
            free(pts);
            return EFX_RENDER_OK;
        }
        if (area2 < 0.0f) {
            reverse_points(pts, n);
        }
    } else if (n < 2) {
        free(pts);
        return EFX_RENDER_OK;
    }

    for (int i = 0; i < n; i++) {
        int next = closed ? (i + 1) % n : (i + 1 < n ? i + 1 : i);
        float dx = pts[next].x - pts[i].x;
        float dy = pts[next].y - pts[i].y;
        float len = sqrtf(dx * dx + dy * dy);
        if (len > EFX_STROKE_EPS) {
            pts[i].dx = dx / len;
            pts[i].dy = dy / len;
            pts[i].len = len;
        }
    }
    *out_points = pts;
    *out_count = n;
    return EFX_RENDER_OK;
}

static void calculate_joins(efx_stroke_point *pts, int n, int closed, float w,
                            const efx_stroke_style *style) {
    float iw = w > 0.0f ? 1.0f / w : 0.0f;
    for (int i = 0; i < n; i++) {
        if (!closed && (i == 0 || i == n - 1)) {
            continue;
        }
        int prev = (i + n - 1) % n;
        float dlx0 = pts[prev].dy;
        float dly0 = -pts[prev].dx;
        float dlx1 = pts[i].dy;
        float dly1 = -pts[i].dx;
        pts[i].dmx = (dlx0 + dlx1) * 0.5f;
        pts[i].dmy = (dly0 + dly1) * 0.5f;
        float dmr2 = pts[i].dmx * pts[i].dmx + pts[i].dmy * pts[i].dmy;
        if (dmr2 > 1e-6f) {
            float scale = 1.0f / dmr2;
            if (scale > 600.0f) {
                scale = 600.0f;
            }
            pts[i].dmx *= scale;
            pts[i].dmy *= scale;
        }
        float cross = pts[i].dx * pts[prev].dy - pts[prev].dx * pts[i].dy;
        if (cross > 0.0f) {
            pts[i].flags |= EFX_STROKE_PT_LEFT;
        }
        float limit = fmaxf(1.01f, fminf(pts[prev].len, pts[i].len) * iw);
        if (dmr2 * limit * limit < 1.0f) {
            pts[i].flags |= EFX_STROKE_PT_INNERBEVEL;
        }
        if (style->join == EFX_STROKE_JOIN_BEVEL ||
            dmr2 * style->miter_limit * style->miter_limit < 1.0f) {
            pts[i].flags |= EFX_STROKE_PT_BEVEL;
        }
    }
}

/* --------------------------------------------------------------- geometry */

static void choose_bevel(int bevel, const efx_stroke_point *p0,
                         const efx_stroke_point *p1, float w, float *x0,
                         float *y0, float *x1, float *y1) {
    if (bevel) {
        *x0 = p1->x + p0->dy * w;
        *y0 = p1->y - p0->dx * w;
        *x1 = p1->x + p1->dy * w;
        *y1 = p1->y - p1->dx * w;
    } else {
        *x0 = *x1 = p1->x + p1->dmx * w;
        *y0 = *y1 = p1->y + p1->dmy * w;
    }
}

static void emit_bevel_join(efx_stroke_builder *b,
                            const efx_stroke_point *p0,
                            const efx_stroke_point *p1, float w) {
    float dlx0 = p0->dy;
    float dly0 = -p0->dx;
    float dlx1 = p1->dy;
    float dly1 = -p1->dx;
    if (p1->flags & EFX_STROKE_PT_LEFT) {
        float lx0, ly0, lx1, ly1;
        choose_bevel((p1->flags & EFX_STROKE_PT_INNERBEVEL) != 0, p0, p1, w,
                     &lx0, &ly0, &lx1, &ly1);
        sb_strip(b, lx0, ly0);
        sb_strip(b, p1->x - dlx0 * w, p1->y - dly0 * w);
        if (p1->flags & EFX_STROKE_PT_BEVEL) {
            sb_strip(b, lx0, ly0);
            sb_strip(b, p1->x - dlx0 * w, p1->y - dly0 * w);
            sb_strip(b, lx1, ly1);
            sb_strip(b, p1->x - dlx1 * w, p1->y - dly1 * w);
        } else {
            float rx0 = p1->x - p1->dmx * w;
            float ry0 = p1->y - p1->dmy * w;
            sb_strip(b, p1->x, p1->y);
            sb_strip(b, p1->x - dlx0 * w, p1->y - dly0 * w);
            sb_strip(b, rx0, ry0);
            sb_strip(b, rx0, ry0);
            sb_strip(b, p1->x, p1->y);
            sb_strip(b, p1->x - dlx1 * w, p1->y - dly1 * w);
        }
        sb_strip(b, lx1, ly1);
        sb_strip(b, p1->x - dlx1 * w, p1->y - dly1 * w);
    } else {
        float rx0, ry0, rx1, ry1;
        choose_bevel((p1->flags & EFX_STROKE_PT_INNERBEVEL) != 0, p0, p1, -w,
                     &rx0, &ry0, &rx1, &ry1);
        sb_strip(b, p1->x + dlx0 * w, p1->y + dly0 * w);
        sb_strip(b, rx0, ry0);
        if (p1->flags & EFX_STROKE_PT_BEVEL) {
            sb_strip(b, p1->x + dlx0 * w, p1->y + dly0 * w);
            sb_strip(b, rx0, ry0);
            sb_strip(b, p1->x + dlx1 * w, p1->y + dly1 * w);
            sb_strip(b, rx1, ry1);
        } else {
            float lx0 = p1->x + p1->dmx * w;
            float ly0 = p1->y + p1->dmy * w;
            sb_strip(b, p1->x + dlx0 * w, p1->y + dly0 * w);
            sb_strip(b, p1->x, p1->y);
            sb_strip(b, lx0, ly0);
            sb_strip(b, lx0, ly0);
            sb_strip(b, p1->x + dlx1 * w, p1->y + dly1 * w);
            sb_strip(b, p1->x, p1->y);
        }
        sb_strip(b, p1->x + dlx1 * w, p1->y + dly1 * w);
        sb_strip(b, rx1, ry1);
    }
}

static void emit_join(efx_stroke_builder *b, const efx_stroke_point *p0,
                      const efx_stroke_point *p1, float w) {
    if (p1->flags & (EFX_STROKE_PT_BEVEL | EFX_STROKE_PT_INNERBEVEL)) {
        emit_bevel_join(b, p0, p1, w);
    } else {
        sb_strip(b, p1->x + p1->dmx * w, p1->y + p1->dmy * w);
        sb_strip(b, p1->x - p1->dmx * w, p1->y - p1->dmy * w);
    }
}

static void emit_cap_start(efx_stroke_builder *b, const efx_stroke_point *p0,
                           const efx_stroke_point *p1, float w,
                           const efx_stroke_style *style) {
    float dx = p1->x - p0->x;
    float dy = p1->y - p0->y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len > EFX_STROKE_EPS) {
        dx /= len;
        dy /= len;
    }
    float d = style->cap == EFX_STROKE_CAP_SQUARE ? w : 0.0f;
    float px = p0->x - dx * d;
    float py = p0->y - dy * d;
    float dlx = dy;
    float dly = -dx;
    sb_strip(b, px + dlx * w, py + dly * w);
    sb_strip(b, px - dlx * w, py - dly * w);
}

static void emit_cap_end(efx_stroke_builder *b, const efx_stroke_point *p0,
                         const efx_stroke_point *p1, float w,
                         const efx_stroke_style *style) {
    float dx = p1->x - p0->x;
    float dy = p1->y - p0->y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len > EFX_STROKE_EPS) {
        dx /= len;
        dy /= len;
    }
    float d = style->cap == EFX_STROKE_CAP_SQUARE ? w : 0.0f;
    float px = p1->x + dx * d;
    float py = p1->y + dy * d;
    float dlx = dy;
    float dly = -dx;
    sb_strip(b, px + dlx * w, py + dly * w);
    sb_strip(b, px - dlx * w, py - dly * w);
}

static void emit_path(efx_stroke_builder *b, const efx_stroke_point *pts, int n,
                      int closed, const efx_stroke_style *style) {
    float w = style->width * 0.5f;
    if (closed) {
        emit_join(b, &pts[n - 1], &pts[0], w);
        for (int i = 1; i < n; i++) {
            emit_join(b, &pts[i - 1], &pts[i], w);
        }
        if (b->have_first) {
            sb_strip(b, b->fx0, b->fy0);
            sb_strip(b, b->fx1, b->fy1);
        }
    } else {
        emit_cap_start(b, &pts[0], &pts[1], w, style);
        for (int i = 1; i < n - 1; i++) {
            emit_join(b, &pts[i - 1], &pts[i], w);
        }
        emit_cap_end(b, &pts[n - 2], &pts[n - 1], w, style);
    }
}

/* fill a local-space rect as two independent triangles */
static void emit_rect_fill(efx_stroke_builder *b, float x0, float y0, float x1,
                           float y1) {
    sb_tri(b, x0, y0, x1, y0, x1, y1);
    sb_tri(b, x0, y0, x1, y1, x0, y1);
}

/* fill a local-space circle fan; the first rim point is +x, advancing
 * clockwise in the y-down frame, matching the tier-1 fill tessellation */
static void emit_circle_fill(efx_stroke_builder *b, float radius, int segments) {
    float step = (float)(2.0 * M_PI) / (float)segments;
    for (int i = 0; i < segments; i++) {
        float a0 = step * (float)i;
        float a1 = step * (float)(i + 1);
        sb_tri(b, 0.0f, 0.0f, cosf(a0) * radius, sinf(a0) * radius,
               cosf(a1) * radius, sinf(a1) * radius);
    }
}

static int finish_stroke(efx_stroke_builder *b, const float color[4],
                         int blend_override) {
    if (b->oom) {
        free(b->xy);
        return EFX_RENDER_ERR_NOMEM;
    }
    int rc = EFX_RENDER_OK;
    if (b->count > 0) {
        rc = efx_render_shape_triangles(b->xy, b->count / 2, color, 0,
                                        blend_override);
    }
    free(b->xy);
    return rc;
}

/* -------------------------------------------------------------- public API */

int efx_render_shape_rect_stroke(float x, float y, float w, float h,
                                 const float color[4], float rotation_deg,
                                 float scale, float origin_x, float origin_y,
                                 int has_origin,
                                 const efx_stroke_style *stroke,
                                 int blend_override) {
    if (!isfinite(x) || !isfinite(y) || !isfinite(w) || !isfinite(h) ||
        !stroke_style_valid(stroke) || !stroke_color_valid(color) ||
        !stroke_transform_valid(rotation_deg, scale, origin_x, origin_y)) {
        return EFX_RENDER_ERR_ARG;
    }
    if (w <= 0.0f || h <= 0.0f || stroke->width <= 0.0f) {
        return EFX_RENDER_OK;
    }
    float half = stroke->width * 0.5f;
    efx_affine m = efx_quad_matrix(x, y, has_origin ? origin_x : w * 0.5f,
                                   has_origin ? origin_y : h * 0.5f,
                                   rotation_deg, scale);
    efx_stroke_builder b;
    memset(&b, 0, sizeof(b));
    b.m = &m;
    if (stroke->width >= fminf(w, h)) {
        emit_rect_fill(&b, -half, -half, w + half, h + half);
        return finish_stroke(&b, color, blend_override);
    }
    float pts[8] = {0.0f, 0.0f, w, 0.0f, w, h, 0.0f, h};
    efx_stroke_point *path = NULL;
    int n = 0;
    int rc = prepare_path(pts, 4, 1, &path, &n);
    if (rc != EFX_RENDER_OK) {
        return rc;
    }
    if (n >= 3) {
        calculate_joins(path, n, 1, half, stroke);
        emit_path(&b, path, n, 1, stroke);
    }
    free(path);
    return finish_stroke(&b, color, blend_override);
}

int efx_render_shape_circle_stroke(float x, float y, float radius,
                                   int segments, const float color[4],
                                   float rotation_deg, float scale,
                                   float origin_x, float origin_y,
                                   int has_origin,
                                   const efx_stroke_style *stroke,
                                   int blend_override) {
    if (!isfinite(x) || !isfinite(y) || !isfinite(radius) ||
        !stroke_style_valid(stroke) || !stroke_color_valid(color) ||
        !stroke_transform_valid(rotation_deg, scale, origin_x, origin_y)) {
        return EFX_RENDER_ERR_ARG;
    }
    if (segments < EFX_STROKE_SEGMENT_MIN ||
        segments > EFX_STROKE_SEGMENT_MAX) {
        return EFX_RENDER_ERR_ARG;
    }
    if (radius <= 0.0f || stroke->width <= 0.0f) {
        return EFX_RENDER_OK;
    }
    float half = stroke->width * 0.5f;
    efx_affine m = efx_quad_matrix(x, y, has_origin ? origin_x : 0.0f,
                                   has_origin ? origin_y : 0.0f, rotation_deg,
                                   scale);
    efx_stroke_builder b;
    memset(&b, 0, sizeof(b));
    b.m = &m;
    if (stroke->width >= radius * 2.0f) {
        emit_circle_fill(&b, radius + half, segments);
        return finish_stroke(&b, color, blend_override);
    }
    float *pts = malloc((size_t)segments * 2 * sizeof(float));
    if (!pts) {
        return EFX_RENDER_ERR_NOMEM;
    }
    float step = (float)(2.0 * M_PI) / (float)segments;
    for (int i = 0; i < segments; i++) {
        float a = step * (float)i;
        pts[i * 2] = cosf(a) * radius;
        pts[i * 2 + 1] = sinf(a) * radius;
    }
    efx_stroke_point *path = NULL;
    int n = 0;
    int rc = prepare_path(pts, segments, 1, &path, &n);
    free(pts);
    if (rc != EFX_RENDER_OK) {
        return rc;
    }
    if (n >= 3) {
        calculate_joins(path, n, 1, half, stroke);
        emit_path(&b, path, n, 1, stroke);
    }
    free(path);
    return finish_stroke(&b, color, blend_override);
}

int efx_render_shape_polygon_stroke(const float *points, int point_count,
                                    const float color[4], float rotation_deg,
                                    float scale, float origin_x,
                                    float origin_y, int has_origin,
                                    const efx_stroke_style *stroke,
                                    int blend_override) {
    if (!points || point_count < 3 || point_count > EFX_STROKE_POINT_MAX ||
        !points_finite(points, point_count) ||
        !stroke_style_valid(stroke) || !stroke_color_valid(color) ||
        !stroke_transform_valid(rotation_deg, scale, origin_x, origin_y)) {
        return EFX_RENDER_ERR_ARG;
    }
    if (stroke->width <= 0.0f) {
        return EFX_RENDER_OK;
    }
    float minx = points[0], miny = points[1];
    float maxx = points[0], maxy = points[1];
    for (int i = 1; i < point_count; i++) {
        float px = points[i * 2], py = points[i * 2 + 1];
        if (px < minx) minx = px;
        if (px > maxx) maxx = px;
        if (py < miny) miny = py;
        if (py > maxy) maxy = py;
    }
    float cx = (minx + maxx) * 0.5f;
    float cy = (miny + maxy) * 0.5f;
    float *local = malloc((size_t)point_count * 2 * sizeof(float));
    if (!local) {
        return EFX_RENDER_ERR_NOMEM;
    }
    for (int i = 0; i < point_count; i++) {
        local[i * 2] = points[i * 2] - cx;
        local[i * 2 + 1] = points[i * 2 + 1] - cy;
    }
    efx_stroke_point *path = NULL;
    int n = 0;
    int rc = prepare_path(local, point_count, 1, &path, &n);
    free(local);
    if (rc != EFX_RENDER_OK) {
        return rc;
    }
    efx_affine m = efx_quad_matrix(cx, cy, has_origin ? origin_x : 0.0f,
                                   has_origin ? origin_y : 0.0f, rotation_deg,
                                   scale);
    efx_stroke_builder b;
    memset(&b, 0, sizeof(b));
    b.m = &m;
    if (n >= 3) {
        calculate_joins(path, n, 1, stroke->width * 0.5f, stroke);
        emit_path(&b, path, n, 1, stroke);
    }
    free(path);
    return finish_stroke(&b, color, blend_override);
}

int efx_render_shape_polyline(const float *points, int point_count,
                              const float color[4],
                              const efx_stroke_style *stroke,
                              int blend_override) {
    if (!points_finite(points, point_count) || point_count < 2 ||
        !stroke_style_valid(stroke) || !stroke_color_valid(color)) {
        return EFX_RENDER_ERR_ARG;
    }
    if (stroke->width <= 0.0f) {
        return EFX_RENDER_OK;
    }
    efx_stroke_point *path = NULL;
    int n = 0;
    int rc = prepare_path(points, point_count, 0, &path, &n);
    if (rc != EFX_RENDER_OK) {
        return rc;
    }
    efx_stroke_builder b;
    memset(&b, 0, sizeof(b));
    if (n >= 2) {
        calculate_joins(path, n, 0, stroke->width * 0.5f, stroke);
        emit_path(&b, path, n, 0, stroke);
    }
    free(path);
    return finish_stroke(&b, color, blend_override);
}
