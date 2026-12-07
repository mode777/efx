/*
 * 2D shape fill/stroke wire natives (tiers 1/2). Option bags are validated
 * once in the shared prelude (ADR 0049); this file only marshals normalized
 * values into the render module's geometry. Fill mode keeps the tier-1 path;
 * line mode routes through the shared miter tessellator.
 */
#include "api/api_internal.h"

#include <math.h>

/* read a Float32Array/TypedArray's backing store */
static float *shape_wire_f32(JSContext *ctx, JSValueConst v, size_t *out_len) {
    size_t blen = 0;
    uint8_t *bytes = NULL;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, v, NULL, NULL, NULL);
    if (JS_IsException(ab)) {
        JS_FreeValue(ctx, JS_GetException(ctx));
        return NULL;
    }
    bytes = JS_GetArrayBuffer(ctx, &blen, ab);
    JS_FreeValue(ctx, ab);
    if (!bytes || blen % sizeof(float) != 0) {
        return NULL;
    }
    *out_len = blen / sizeof(float);
    return (float *)bytes;
}

static int shape_read_doubles(JSContext *ctx, JSValueConst *argv, int count,
                              double *out) {
    for (int i = 0; i < count; i++) {
        if (JS_ToFloat64(ctx, &out[i], argv[i]) < 0) {
            return -1;
        }
    }
    return 0;
}

static int shape_read_stroke(JSContext *ctx, JSValueConst width_arg,
                             JSValueConst join_arg, JSValueConst limit_arg,
                             efx_stroke_style *out) {
    double width = 0.0, limit = 0.0;
    int join = 0;
    if (JS_ToFloat64(ctx, &width, width_arg) < 0 ||
        JS_ToInt32(ctx, &join, join_arg) < 0 ||
        JS_ToFloat64(ctx, &limit, limit_arg) < 0) {
        return -1;
    }
    out->width = (float)width;
    out->join = join;
    out->miter_limit = (float)limit;
    out->cap = EFX_STROKE_CAP_BUTT;
    return 0;
}

static JSValue shape_result(JSContext *ctx, int rc, const char *what) {
    switch (rc) {
    case EFX_RENDER_OK:
        return JS_UNDEFINED;
    case EFX_RENDER_ERR_BUDGET:
        return efx_api_range_error(ctx, "display list budget exceeded");
    case EFX_RENDER_ERR_SINK:
        return efx_api_generic_error(
            ctx, "no render surface (draw calls need a window)");
    case EFX_RENDER_ERR_FEEDBACK:
        return efx_api_type_error(
            ctx, "cannot sample the render target being drawn into");
    case EFX_RENDER_ERR_ARG:
        return efx_api_range_error(ctx, "invalid shape geometry");
    case EFX_RENDER_ERR_NOMEM:
        return efx_api_generic_error(ctx, "out of memory");
    default:
        return efx_api_generic_error(ctx, what);
    }
}

/* (x, y, w, h, cr, cg, cb, ca, rotation, scale, ox, oy, hasOrigin, blend,
 *  mode, lineWidth, join, miterLimit) */
JSValue efx_js_draw_shape_rect_wire(JSContext *ctx, JSValueConst this_val,
                                    int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 18) {
        return efx_api_type_error(ctx, "shape rect wire requires 18 arguments");
    }
    double d[12];
    int has_origin = 0, blend = -1, mode = 0;
    efx_stroke_style stroke;
    if (shape_read_doubles(ctx, argv, 12, d) != 0 ||
        JS_ToInt32(ctx, &has_origin, argv[12]) < 0 ||
        JS_ToInt32(ctx, &blend, argv[13]) < 0 ||
        JS_ToInt32(ctx, &mode, argv[14]) < 0 ||
        shape_read_stroke(ctx, argv[15], argv[16], argv[17], &stroke) != 0) {
        return JS_EXCEPTION;
    }
    float color[4] = {(float)d[4], (float)d[5], (float)d[6], (float)d[7]};
    int rc;
    if (mode == EFX_SHAPE_MODE_LINE) {
        rc = efx_render_shape_rect_stroke(
            (float)d[0], (float)d[1], (float)d[2], (float)d[3], color,
            (float)d[8], (float)d[9], (float)d[10], (float)d[11], has_origin,
            &stroke, blend);
    } else if (mode == EFX_SHAPE_MODE_FILL) {
        rc = efx_render_shape_rect((float)d[0], (float)d[1], (float)d[2],
                                   (float)d[3], color, (float)d[8],
                                   (float)d[9], (float)d[10], (float)d[11],
                                   has_origin, blend);
    } else {
        rc = EFX_RENDER_ERR_ARG;
    }
    return shape_result(ctx, rc, "drawRect failed");
}

/* (x, y, radius, segments, cr, cg, cb, ca, rotation, scale, ox, oy,
 *  hasOrigin, blend, mode, lineWidth, join, miterLimit) */
JSValue efx_js_draw_shape_circle_wire(JSContext *ctx, JSValueConst this_val,
                                      int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 18) {
        return efx_api_type_error(ctx,
                                  "shape circle wire requires 18 arguments");
    }
    double pos[3];
    double rest[8];
    int segments = 0, has_origin = 0, blend = -1, mode = 0;
    efx_stroke_style stroke;
    if (shape_read_doubles(ctx, argv, 3, pos) != 0 ||
        JS_ToInt32(ctx, &segments, argv[3]) < 0 ||
        shape_read_doubles(ctx, &argv[4], 8, rest) != 0 ||
        JS_ToInt32(ctx, &has_origin, argv[12]) < 0 ||
        JS_ToInt32(ctx, &blend, argv[13]) < 0 ||
        JS_ToInt32(ctx, &mode, argv[14]) < 0 ||
        shape_read_stroke(ctx, argv[15], argv[16], argv[17], &stroke) != 0) {
        return JS_EXCEPTION;
    }
    float color[4] = {(float)rest[0], (float)rest[1], (float)rest[2],
                      (float)rest[3]};
    int rc;
    if (mode == EFX_SHAPE_MODE_LINE) {
        rc = efx_render_shape_circle_stroke(
            (float)pos[0], (float)pos[1], (float)pos[2], segments, color,
            (float)rest[4], (float)rest[5], (float)rest[6], (float)rest[7],
            has_origin, &stroke, blend);
    } else if (mode == EFX_SHAPE_MODE_FILL) {
        rc = efx_render_shape_circle((float)pos[0], (float)pos[1],
                                     (float)pos[2], segments, color,
                                     (float)rest[4], (float)rest[5],
                                     (float)rest[6], (float)rest[7],
                                     has_origin, blend);
    } else {
        rc = EFX_RENDER_ERR_ARG;
    }
    return shape_result(ctx, rc, "drawCircle failed");
}

/* (points Float32Array, point_count, cr, cg, cb, ca, rotation, scale, ox, oy,
 *  hasOrigin, blend, mode, lineWidth, join, miterLimit) */
JSValue efx_js_draw_shape_polygon_wire(JSContext *ctx, JSValueConst this_val,
                                       int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 16) {
        return efx_api_type_error(ctx,
                                  "shape polygon wire requires 16 arguments");
    }
    int point_count = 0;
    if (JS_ToInt32(ctx, &point_count, argv[1]) < 0) {
        return JS_EXCEPTION;
    }
    size_t len = 0;
    float *points = shape_wire_f32(ctx, argv[0], &len);
    if (!points || point_count < 0 || len < (size_t)point_count * 2) {
        return efx_api_type_error(ctx, "shape polygon points");
    }
    double d[8];
    int has_origin = 0, blend = -1, mode = 0;
    efx_stroke_style stroke;
    if (shape_read_doubles(ctx, &argv[2], 8, d) != 0 ||
        JS_ToInt32(ctx, &has_origin, argv[10]) < 0 ||
        JS_ToInt32(ctx, &blend, argv[11]) < 0 ||
        JS_ToInt32(ctx, &mode, argv[12]) < 0 ||
        shape_read_stroke(ctx, argv[13], argv[14], argv[15], &stroke) != 0) {
        return JS_EXCEPTION;
    }
    float color[4] = {(float)d[0], (float)d[1], (float)d[2], (float)d[3]};
    int rc;
    if (mode == EFX_SHAPE_MODE_LINE) {
        rc = efx_render_shape_polygon_stroke(
            points, point_count, color, (float)d[4], (float)d[5], (float)d[6],
            (float)d[7], has_origin, &stroke, blend);
    } else if (mode == EFX_SHAPE_MODE_FILL) {
        rc = efx_render_shape_polygon(points, point_count, color, (float)d[4],
                                      (float)d[5], (float)d[6], (float)d[7],
                                      has_origin, blend);
    } else {
        rc = EFX_RENDER_ERR_ARG;
    }
    return shape_result(ctx, rc, "drawPolygon failed");
}

/* (points Float32Array, point_count, cr, cg, cb, ca, lineWidth, join,
 *  miterLimit, cap, blend) */
JSValue efx_js_draw_shape_line_wire(JSContext *ctx, JSValueConst this_val,
                                    int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 11) {
        return efx_api_type_error(ctx, "shape line wire requires 11 arguments");
    }
    int point_count = 0;
    if (JS_ToInt32(ctx, &point_count, argv[1]) < 0) {
        return JS_EXCEPTION;
    }
    size_t len = 0;
    float *points = shape_wire_f32(ctx, argv[0], &len);
    if (!points || point_count < 0 || len < (size_t)point_count * 2) {
        return efx_api_type_error(ctx, "shape line points");
    }
    double d[4], line_width = 0.0, miter_limit = 0.0;
    int join = 0, cap = 0, blend = -1;
    efx_stroke_style stroke;
    if (shape_read_doubles(ctx, &argv[2], 4, d) != 0 ||
        JS_ToFloat64(ctx, &line_width, argv[6]) < 0 ||
        JS_ToInt32(ctx, &join, argv[7]) < 0 ||
        JS_ToFloat64(ctx, &miter_limit, argv[8]) < 0 ||
        JS_ToInt32(ctx, &cap, argv[9]) < 0 ||
        JS_ToInt32(ctx, &blend, argv[10]) < 0) {
        return JS_EXCEPTION;
    }
    stroke.width = (float)line_width;
    stroke.join = join;
    stroke.miter_limit = (float)miter_limit;
    stroke.cap = cap;
    float color[4] = {(float)d[0], (float)d[1], (float)d[2], (float)d[3]};
    int rc = efx_render_shape_polyline(points, point_count, color, &stroke,
                                       blend);
    return shape_result(ctx, rc, "drawLine failed");
}
