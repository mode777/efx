#include "bridge_internal.h"

#include <math.h>


EMSCRIPTEN_KEEPALIVE void efx_bridge_set_clear_color(float r, float g, float b, float a) {
    float c[4] = {r, g, b, a};
    efx_render_set_clear_color(c);
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_set_camera(float fw, float fh, float x, float y,
                                                float zoom, float rotation) {
    efx_camera2d cam;
    memset(&cam, 0, sizeof(cam));
    cam.frame_w = fw;
    cam.frame_h = fh;
    cam.x = x;
    cam.y = y;
    cam.zoom = zoom;
    cam.rotation = rotation;
    efx_render_set_camera(&cam);
}

/* F17: normalized values arrive from the shared prelude; returns an
 * EFX_RENDER_* code the JS wrapper maps to an exception. */
EMSCRIPTEN_KEEPALIVE int efx_bridge_set_clip_rect(int active, float x, float y,
                                                  float w, float h) {
    return efx_render_set_clip_rect(active, x, y, w, h);
}

typedef struct {
    uint8_t *pixels;
    int w, h;
    int format; /* EFX_TEX_FORMAT_* */
    int alive;
} img_slot;

static struct {
    img_slot *slots;
    int count, cap;
} IMG;

static img_slot *img_get(int id) {
    if (id <= 0 || id > IMG.count) {
        return NULL;
    }
    return &IMG.slots[id - 1];
}

EMSCRIPTEN_KEEPALIVE uint8_t *efx_bridge_imagedata_alloc(int bytes) {
    if (bytes <= 0) {
        return NULL;
    }
    return (uint8_t *)malloc((size_t)bytes);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_imagedata_commit(int w, int h,
                                                     uint8_t *pixels,
                                                     int format) {
    if (IMG.count >= IMG.cap) {
        int cap = IMG.cap ? IMG.cap * 2 : 64;
        img_slot *grown = realloc(IMG.slots, (size_t)cap * sizeof(img_slot));
        if (!grown) {
            return 0;
        }
        IMG.slots = grown;
        IMG.cap = cap;
    }
    img_slot *s = &IMG.slots[IMG.count];
    memset(s, 0, sizeof(*s));
    s->pixels = pixels;
    s->w = w;
    s->h = h;
    s->format = format == EFX_TEX_FORMAT_INDEXED8 ? EFX_TEX_FORMAT_INDEXED8
                                                  : EFX_TEX_FORMAT_RGBA8;
    s->alive = 1;
    IMG.count++;
    return IMG.count; /* 1-based id; never reused (wrapper identity stays valid) */
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_imagedata_format(int id) {
    img_slot *s = img_get(id);
    return (s && s->alive) ? s->format : 0;
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_imagedata_destroy(int id) {
    img_slot *s = img_get(id);
    if (!s || !s->alive) {
        return;
    }
    s->alive = 0;
    free(s->pixels);
    s->pixels = NULL;
}

/* image-heightfield: expose a live image slot to the 3D bridge (0 = not
 * alive); the pixels stay bridge-owned and are only read */
int web_image_view(int id, int *w, int *h, const uint8_t **pixels) {
    img_slot *s = img_get(id);
    if (!s || !s->alive || !s->pixels) {
        return 0;
    }
    *w = s->w;
    *h = s->h;
    *pixels = s->pixels;
    return 1;
}

EMSCRIPTEN_KEEPALIVE double efx_bridge_texture_create(int id, int wrap,
                                                      int filter,
                                                      int mipmaps,
                                                      int dynamic) {
    img_slot *s = img_get(id);
    if (!s || !s->alive) {
        return 0;
    }
    return (double)efx_render_texture_create(s->w, s->h, s->pixels, wrap,
                                             filter, mipmaps, dynamic,
                                             s->format);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_texture_update(double handle, int id) {
    if (efx_render_texture_dynamic((uint64_t)handle) != 1) {
        return 1; /* unknown, destroyed, or not a dynamic texture */
    }
    img_slot *s = img_get(id);
    if (!s || !s->alive) {
        return 4; /* not a live ImageData (JS checks the type first) */
    }
    int w = 0, h = 0;
    efx_render_texture_size((uint64_t)handle, &w, &h);
    if (s->w != w || s->h != h) {
        return 3; /* size mismatch */
    }
    if (s->format != efx_render_texture_format((uint64_t)handle)) {
        return 5; /* pixel format mismatch */
    }
    return efx_render_texture_update((uint64_t)handle, s->pixels) == EFX_RENDER_OK
               ? 0
               : 1;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_texture_update_region(
    double handle, int id, int x, int y, int src_x, int src_y, int w, int h) {
    if (efx_render_texture_dynamic((uint64_t)handle) != 1) {
        return 1; /* unknown, destroyed, or not a dynamic texture */
    }
    img_slot *s = img_get(id);
    if (!s || !s->alive) {
        return 4; /* not a live ImageData (JS checks the type first) */
    }
    if (s->format != efx_render_texture_format((uint64_t)handle)) {
        return 5; /* pixel format mismatch */
    }
    int tw = 0, th = 0;
    efx_render_texture_size((uint64_t)handle, &tw, &th);
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > tw || y + h > th ||
        src_x < 0 || src_y < 0 || src_x + w > s->w || src_y + h > s->h) {
        return 6; /* region outside destination/source bounds */
    }
    efx_texture_update_region region = {
        .x = x,
        .y = y,
        .src_x = src_x,
        .src_y = src_y,
        .w = w,
        .h = h,
        .src_w = s->w,
        .src_h = s->h,
    };
    return efx_render_texture_update_region((uint64_t)handle, &region,
                                             s->pixels) == EFX_RENDER_OK
               ? 0
               : 1;
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_texture_destroy(double handle) {
    efx_render_texture_destroy((uint64_t)handle);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_texture_width(double handle) {
    int w = 0, h = 0;
    efx_render_texture_size((uint64_t)handle, &w, &h);
    return w;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_texture_height(double handle) {
    int w = 0, h = 0;
    efx_render_texture_size((uint64_t)handle, &w, &h);
    return h;
}

EMSCRIPTEN_KEEPALIVE double efx_bridge_white_texture(void) {
    return (double)efx_render_white_texture();
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_sample_indexed(double handle) {
    return efx_render_texture_format((uint64_t)handle) ==
           EFX_TEX_FORMAT_INDEXED8;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_set_palette(int index,
                                                const float *colors) {
    if (!colors) {
        return EFX_RENDER_ERR_ARG;
    }
    uint8_t packed[EFX_PALETTE_COLORS * 4];
    for (int i = 0; i < EFX_PALETTE_COLORS * 4; i++) {
        float v = colors[i];
        if (!isfinite(v)) {
            return EFX_RENDER_ERR_ARG;
        }
        if (v < 0.0f) v = 0.0f;
        if (v > 1.0f) v = 1.0f;
        packed[i] = (uint8_t)(v * 255.0f + 0.5f);
    }
    return efx_render_palette_set(index, packed);
}
EMSCRIPTEN_KEEPALIVE int efx_bridge_imagedata_width(int id) {
    img_slot *s = img_get(id);
    return s ? s->w : 0;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_imagedata_height(int id) {
    img_slot *s = img_get(id);
    return s ? s->h : 0;
}

/* 2D shape fills/strokes (tiers 1/2): normalized values arrive from the shared
 * prelude; returns an EFX_RENDER_* code the JS wrapper maps to an exception. */
EMSCRIPTEN_KEEPALIVE int efx_bridge_shape_rect(
    float x, float y, float w, float h, float cr, float cg, float cb, float ca,
    float rotation, float scale, float ox, float oy, int has_origin,
    int blend, int mode, float line_width, int join, float miter_limit) {
    float color[4] = {cr, cg, cb, ca};
    if (mode == EFX_SHAPE_MODE_LINE) {
        efx_stroke_style stroke = {line_width, join, miter_limit,
                                   EFX_STROKE_CAP_BUTT};
        return efx_render_shape_rect_stroke(x, y, w, h, color, rotation, scale,
                                            ox, oy, has_origin, &stroke,
                                            blend);
    }
    if (mode != EFX_SHAPE_MODE_FILL) {
        return EFX_RENDER_ERR_ARG;
    }
    return efx_render_shape_rect(x, y, w, h, color, rotation, scale, ox, oy,
                                 has_origin, blend);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_shape_circle(
    float x, float y, float radius, int segments, float cr, float cg, float cb,
    float ca, float rotation, float scale, float ox, float oy, int has_origin,
    int blend, int mode, float line_width, int join, float miter_limit) {
    float color[4] = {cr, cg, cb, ca};
    if (mode == EFX_SHAPE_MODE_LINE) {
        efx_stroke_style stroke = {line_width, join, miter_limit,
                                   EFX_STROKE_CAP_BUTT};
        return efx_render_shape_circle_stroke(x, y, radius, segments, color,
                                              rotation, scale, ox, oy,
                                              has_origin, &stroke, blend);
    }
    if (mode != EFX_SHAPE_MODE_FILL) {
        return EFX_RENDER_ERR_ARG;
    }
    return efx_render_shape_circle(x, y, radius, segments, color, rotation,
                                   scale, ox, oy, has_origin, blend);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_shape_polygon(
    const float *points, int count, float cr, float cg, float cb, float ca,
    float rotation, float scale, float ox, float oy, int has_origin,
    int blend, int mode, float line_width, int join, float miter_limit) {
    float color[4] = {cr, cg, cb, ca};
    if (mode == EFX_SHAPE_MODE_LINE) {
        efx_stroke_style stroke = {line_width, join, miter_limit,
                                   EFX_STROKE_CAP_BUTT};
        return efx_render_shape_polygon_stroke(points, count, color, rotation,
                                               scale, ox, oy, has_origin,
                                               &stroke, blend);
    }
    if (mode != EFX_SHAPE_MODE_FILL) {
        return EFX_RENDER_ERR_ARG;
    }
    return efx_render_shape_polygon(points, count, color, rotation, scale, ox,
                                    oy, has_origin, blend);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_shape_line(
    const float *points, int count, float cr, float cg, float cb, float ca,
    float line_width, int join, float miter_limit, int cap, int blend) {
    float color[4] = {cr, cg, cb, ca};
    efx_stroke_style stroke = {line_width, join, miter_limit, cap};
    return efx_render_shape_polyline(points, count, color, &stroke, blend);
}
