/*
 * Headless JS-API tests for the F2 2D layer: installs a mock GPU sink,
 * runs the real quickjs runtime + api bindings, and asserts semantics by
 * driving JS snippets and inspecting the display list from C.
 * Usage: efx_api_tests [<case>] ; exit 0 = pass.
 */
#include "render/render.h"
#include "resource/resource.h"
#include "runtime/runtime.h"
#include "runtime/clock.h"
#include "runtime/runtime_internal.h"
#include "input/input.h"
#include "audio/audio.h"
#include "input/gamepad.h"

#include <stdlib.h>

#include "../test_support.h"

#ifndef EFX_RES_FIXTURES
#define EFX_RES_FIXTURES "tests/fixtures/resource"
#endif
#ifndef EFX_MOD_FIXTURES
#define EFX_MOD_FIXTURES "tests/fixtures/modules"
#endif
#ifndef EFX_MOD_ERROR_FIXTURES
#define EFX_MOD_ERROR_FIXTURES "tests/fixtures/modules_error"
#endif
#ifndef EFX_AUDIO_FIXTURES
#define EFX_AUDIO_FIXTURES "tests/fixtures/audio"
#endif

#define GLTF_SEQ_MAX 8
static int g_seq_wrap[GLTF_SEQ_MAX];
static int g_seq_filter[GLTF_SEQ_MAX];
static int g_seq_mipmaps[GLTF_SEQ_MAX];
static int g_seq_format[GLTF_SEQ_MAX];
static int g_seq_n;
static int g_update_n;
static efx_texture_update_region g_update_regions[16];
static int g_update_formats[16];

static void *mock_create(void *ud, int w, int h, const uint8_t *rgba,
                         int wrap, int filter, int mipmaps, int dynamic,
                         int format) {
    (void)ud; (void)rgba; (void)dynamic;
    if (g_seq_n < GLTF_SEQ_MAX) {
        g_seq_wrap[g_seq_n] = wrap;
        g_seq_filter[g_seq_n] = filter;
        g_seq_mipmaps[g_seq_n] = mipmaps;
        g_seq_format[g_seq_n] = format;
    }
    g_seq_n++;
    size_t bpp = format == EFX_TEX_FORMAT_INDEXED8 ? 1u : 4u;
    return malloc((size_t)(w * h > 0 ? (size_t)w * h * bpp : 1));
}

static void mock_destroy(void *ud, void *native) {
    (void)ud;
    free(native);
}

static void mock_update(void *ud, void *native,
                        const efx_texture_update_region *region,
                        const uint8_t *rgba, int format) {
    (void)ud; (void)native; (void)rgba;
    if (region && g_update_n < 16) {
        g_update_regions[g_update_n] = *region;
        g_update_formats[g_update_n] = format;
    }
    g_update_n++;
}

static const efx_render_sink g_sink = {
    NULL, mock_create, mock_destroy, mock_update, NULL, NULL, NULL, NULL, NULL,
};

static efx_runtime *g_rt;

static int run_js(const char *code) {
    g_update_n = 0;
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) {
        return 1;
    }
    int rc = efx_runtime_eval_string(g_rt, "test", code);
    if (rc == 0) {
        efx_runtime_collect(g_rt);
    }
    return rc;
}

static void end_js(void) {
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
}

#define REQUIRE(c, msg) do { if (!(c)) { end_js(); return fail(msg); } } while (0)

/* JS assertion helper: t(fn, kind) requires fn() to throw a `kind` error */
#define T_HELPER                                                              \
    "function t(fn, kind) {"                                                  \
    "  try { fn(); throw new Error('did not throw'); }"                       \
    "  catch (e) {"                                                           \
    "    if (e instanceof Error && !(e instanceof TypeError) && !(e instanceof RangeError)) throw e;" \
    "    if (!(e instanceof kind)) throw new Error('wrong kind: ' + e);"      \
    "  }"                                                                     \
    "}"

static int ok_js(const char *code) {
    int rc = run_js(code);
    if (rc != 0) {
        fprintf(stderr, "snippet raised unexpectedly: %.120s\n", code);
        return 1;
    }
    return 0;
}

static int err_js(const char *code, const char *what) {
    if (run_js(code) == 0) {
        fprintf(stderr, "snippet did not raise: %s\n", what);
        return 1;
    }
    return 0;
}

static int rec_count(void) {
    int n = 0;
    efx_render_records(&n);
    return n;
}

/* white texture: exists, stable identity, destroy() throws */
static int white(void) {
    REQUIRE(!ok_js("const a = efx.graphics.whiteTexture; const b = efx.graphics.whiteTexture; if (a !== b) throw new Error('identity');"
                   "try { a.destroy(); throw new Error('no'); } catch (e) { if (!(e instanceof TypeError)) throw e; }"),
            "white texture identity/destroy");
    end_js();
    return 0;
}

/* ADR 0052: without a rendering surface the white texture is still available
 * (CPU-only) and drawable; destroy() still throws */
static int white_sinkless(void) {
    efx_render_install_sink(NULL);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    efx_runtime *rt = efx_runtime_new(NULL, 0);
    if (!rt) {
        return fail("runtime");
    }
    const char *code =
        "const w = efx.graphics.whiteTexture;"
        "if (w.width !== 1 || w.height !== 1) throw new Error('white dims');"
        "try { w.destroy(); throw new Error('destroy did not throw'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }"
        "efx.graphics.drawQuad(w, 0, 0, { size: [4, 4] });";
    int rc = efx_runtime_eval_string(rt, "sinkless", code);
    if (rc == 0) {
        efx_runtime_collect(rt);
    }
    int n = rec_count();
    efx_runtime_destroy(rt);
    efx_render_end_frame();
    efx_render_shutdown();
    if (rc != 0) {
        return fail("white sinkless js");
    }
    if (n != 1) {
        return fail("white sinkless record count");
    }
    return 0;
}

/* end-to-end: JS camera + quad options land in the composed record */
static int quad_record(void) {
    const char *code =
        "efx.graphics.setCamera2D({ frame: [640, 480], x: 320, y: 240, zoom: 2, rotation: 0 });"
        "efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0,"
        "  { rotation: 90, scale: 1.5, color: [1, 0, 0, 1], size: [64, 32],"
        "    sourceRect: { x: 0, y: 0, w: 1, h: 1 } });";
    REQUIRE(!ok_js(code), "snippet");
    REQUIRE(rec_count() == 1, "record count");
    efx_camera2d cam = {640, 480, 320, 240, 2, 0};
    efx_affine expect = efx_affine_mul(efx_camera_matrix(&cam, 640, 480),
                                       efx_quad_matrix(0, 0, 32, 16, 90, 1.5f));
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(feq(r[0].u.quad.m.a, expect.a) &&
            feq(r[0].u.quad.m.tx, expect.tx) && feq(r[0].u.quad.m.ty, expect.ty),
            "composed transform mismatch");
    REQUIRE(feq(r[0].u.quad.tw, 1) && feq(r[0].u.quad.sw, 1),
            "source rect/texture size");
    REQUIRE(feq(r[0].u.quad.w, 64) && feq(r[0].u.quad.h, 32),
            "explicit size overrides derivation");
    REQUIRE(feq(r[0].u.quad.color[0], 1) && feq(r[0].u.quad.color[1], 0) &&
            feq(r[0].u.quad.color[3], 1), "tint");
    REQUIRE(r[0].u.quad.blend == EFX_BLEND_ALPHA, "blend");
    end_js();
    return 0;
}

/* 2D shape fills: the prelude installs the verbs, the native geometry lands
 * in one triangle batch per call, and the default camera maps frame-space
 * vertices 1:1. */
static int shape_fill_js(void) {
    const char *code =
        "efx.graphics.setCamera2D({ frame: [640, 480], x: 320, y: 240 });"
        "efx.graphics.drawRect(10, 20, 100, 40,"
        "  { color: [1, 0, 0, 1] });"
        "efx.graphics.drawCircle(320, 240, 50);"
        "efx.graphics.drawPolygon([[0, 0], [100, 0], [30, 30], [0, 100]]);";
    REQUIRE(!ok_js(code), "shape snippet");
    REQUIRE(rec_count() == 3, "shape record count");
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(r[0].type == EFX_RECORD_TRIANGLES &&
                r[1].type == EFX_RECORD_TRIANGLES &&
                r[2].type == EFX_RECORD_TRIANGLES,
            "shape record types");
    REQUIRE(r[0].u.triangles.vertex_count == 6, "rect triangle count");
    REQUIRE(r[1].u.triangles.vertex_count == 32 * 3, "circle triangle count");
    REQUIRE(r[2].u.triangles.vertex_count == 6, "concave quad triangle count");
    REQUIRE(r[0].u.triangles.texture != 0, "shape texture");
    REQUIRE(r[0].u.triangles.blend == EFX_BLEND_ALPHA, "shape blend");
    int vcount = 0;
    const efx_shape_vertex *v = efx_render_shape_vertices(&vcount);
    REQUIRE(v && vcount == 6 + 32 * 3 + 6, "shape vertex pool count");
    REQUIRE(feq(v[0].x, 10) && feq(v[0].y, 20), "rect first corner");
    REQUIRE(feq(v[1].x, 110) && feq(v[1].y, 20), "rect second corner");
    REQUIRE(v[0].rgba == 0xFF0000FFu, "rect packed color");
    REQUIRE(feq(v[6].x, 320) && feq(v[6].y, 240), "circle center");
    REQUIRE(feq(v[7].x, 370) && feq(v[7].y, 240), "circle +x rim point");
    end_js();
    return 0;
}

/* 2D shape line mode and drawLine: normalized stroke options reach the same
 * C tessellator, each call records one triangle batch, and fill stays put. */
static int shape_stroke_js(void) {
    const char *code =
        "efx.graphics.setCamera2D({ frame: [640, 480], x: 320, y: 240 });"
        "efx.graphics.drawRect(10, 20, 100, 40, { mode: 'line', lineWidth: 4 });"
        "efx.graphics.drawCircle(320, 240, 50,"
        "  { mode: 'line', lineWidth: 4, segments: 16 });"
        "efx.graphics.drawPolygon([[0, 0], [100, 0], [50, 80]],"
        "  { mode: 'line', lineWidth: 4, join: 'bevel' });"
        "efx.graphics.drawLine([[10, 200], [110, 200]], { lineWidth: 4 });"
        "efx.graphics.drawLine([[0, 0], [100, 0], [100, 100]],"
        "  { lineWidth: 4, cap: 'square' });";
    REQUIRE(!ok_js(code), "stroke snippet");
    REQUIRE(rec_count() == 5, "stroke record count");
    const efx_record *r = efx_render_records(NULL);
    for (int i = 0; i < 5; i++) {
        REQUIRE(r[i].type == EFX_RECORD_TRIANGLES, "stroke record type");
        REQUIRE(r[i].u.triangles.vertex_count > 0, "stroke vertices");
        REQUIRE(r[i].u.triangles.texture != 0, "stroke texture");
        REQUIRE(r[i].u.triangles.blend == EFX_BLEND_ALPHA, "stroke blend");
    }
    int vcount = 0;
    const efx_shape_vertex *v = efx_render_shape_vertices(&vcount);
    REQUIRE(v && vcount > 0, "stroke vertex pool");
    /* the default camera maps frame-space vertices 1:1; the rectangle stroke
     * starts at its top-left miter point (x - lineWidth/2, y - lineWidth/2) */
    REQUIRE(feq(v[0].x, 8) && feq(v[0].y, 18), "stroke first corner");
    end_js();
    return 0;
}

/* shape defaults: degenerate sizes are no-ops, while malformed options and
 * points throw the documented classes. */
static int shape_validation_js(void) {
    const char *code =
        T_HELPER
        "efx.graphics.drawRect(0, 0, 0, 10);"
        "efx.graphics.drawRect(0, 0, 10, -1);"
        "efx.graphics.drawCircle(0, 0, 0);"
        "efx.graphics.drawPolygon([[0, 0], [10, 0], [20, 0]]);"
        "t(()=>efx.graphics.drawRect(0, 0, 10), TypeError);"
        "t(()=>efx.graphics.drawRect(0, 0, 'x', 10), TypeError);"
        "t(()=>efx.graphics.drawRect(0, 0, Infinity, 10), RangeError);"
        "t(()=>efx.graphics.drawRect(0, 0, 10, 10, { colour: [1,1,1,1] }), TypeError);"
        "t(()=>efx.graphics.drawRect(0, 0, 10, 10, { scale: 0 }), RangeError);"
        "t(()=>efx.graphics.drawRect(0, 0, 10, 10, { segments: 8 }), TypeError);"
        "t(()=>efx.graphics.drawCircle(0, 0, 10, { segments: 2 }), RangeError);"
        "t(()=>efx.graphics.drawCircle(0, 0, 10, { segments: 4.5 }), RangeError);"
        "t(()=>efx.graphics.drawCircle(0, 0, 10, { segments: '8' }), TypeError);"
        "t(()=>efx.graphics.drawPolygon([[0, 0], [1, 1]]), RangeError);"
        "t(()=>efx.graphics.drawPolygon([[0, 0], [1], [2, 2]]), TypeError);"
        "t(()=>efx.graphics.drawPolygon([[0, 0], [1, 1], [2, Infinity]]), RangeError);"
        "t(()=>efx.graphics.drawPolygon('nope'), TypeError);";
    REQUIRE(!ok_js(code), "shape validation snippet");
    REQUIRE(rec_count() == 0, "degenerate/validation records nothing");
    end_js();
    return 0;
}

/* size derivation: explicit size -> sourceRect extent -> texture pixels;
 * scale applies after the size is determined */
static int size_derivation(void) {
    const char *code =
        "const img = efx.graphics.createImageData(64, 32, new Uint8Array(64 * 32 * 4));"
        "const tex = efx.graphics.createTexture(img);"
        "efx.graphics.drawQuad(tex, 0, 0);"                                                    /* texture pixels */
        "efx.graphics.drawQuad(tex, 0, 0, { sourceRect: { x: 0, y: 0, w: 8, h: 4 } });"        /* src extent */
        "efx.graphics.drawQuad(tex, 0, 0, { sourceRect: { x: 0, y: 0, w: 8, h: 4 }, size: [50, 20] });"
        "efx.graphics.drawQuad(tex, 0, 0, { size: [32, 16], scale: 2 });";                     /* scale after size */
    REQUIRE(!ok_js(code), "snippet");
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(rec_count() == 4, "record count");
    REQUIRE(feq(r[0].u.quad.w, 64) && feq(r[0].u.quad.h, 32),
            "derive from texture pixels");
    REQUIRE(feq(r[1].u.quad.w, 8) && feq(r[1].u.quad.h, 4),
            "derive from sourceRect");
    REQUIRE(feq(r[2].u.quad.w, 50) && feq(r[2].u.quad.h, 20),
            "explicit size overrides sourceRect");
    /* scale 2 around the (default center) pivot: matrix a-component = 2 */
    REQUIRE(feq(r[3].u.quad.w, 32) && feq(r[3].u.quad.h, 16) &&
            feq(r[3].u.quad.m.a, 2), "scale applies after size");
    end_js();
    return 0;
}

/* origin: pivot point in quad-local pixels; placement unchanged without
 * rotation/scale; rotation around origin [0,0] fixes the top-left corner */
static int origin_pivot(void) {
    const char *code =
        "const img = efx.graphics.createImageData(64, 32, new Uint8Array(64 * 32 * 4));"
        "const tex = efx.graphics.createTexture(img);"
        "efx.graphics.drawQuad(tex, 10, 20);"
        "efx.graphics.drawQuad(tex, 10, 20, { origin: [50, 100] });"              /* no transform: same */
        "efx.graphics.drawQuad(tex, 10, 20, { origin: [0, 0], rotation: 90 });";  /* pivot at top-left */
    REQUIRE(!ok_js(code), "snippet");
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(rec_count() == 3, "record count");
    /* untransformed: origin must not move the quad */
    REQUIRE(feq(r[0].u.quad.m.tx, r[1].u.quad.m.tx) &&
            feq(r[0].u.quad.m.ty, r[1].u.quad.m.ty) &&
            feq(r[0].u.quad.m.a, r[1].u.quad.m.a),
            "origin must not move an untransformed quad");
    /* origin [0,0] + rotation 90 (y-down, clockwise): local (0,0) maps to
     * (10, 20) and local (64, 0) maps to (10, 20 + 64) */
    REQUIRE(feq(r[2].u.quad.m.a + r[2].u.quad.m.c * 0 + r[2].u.quad.m.tx, 10) &&
            feq(r[2].u.quad.m.b * 0 + r[2].u.quad.m.d * 0 + r[2].u.quad.m.ty, 20),
            "origin pivot corner position");
    REQUIRE(feq(r[2].u.quad.m.a * 64 + r[2].u.quad.m.tx, 10) &&
            feq(r[2].u.quad.m.b * 64 + r[2].u.quad.m.ty, 84),
            "origin pivot rotation direction");
    end_js();
    return 0;
}

/* F17: setClipRect validation, snapshot ordering, copy, and clear */
static int clip_rect_js(void) {
    const char *code =
        T_HELPER
        "t(()=>efx.graphics.setClipRect(), TypeError);"
        "t(()=>efx.graphics.setClipRect(undefined), TypeError);"
        "t(()=>efx.graphics.setClipRect(5), TypeError);"
        "t(()=>efx.graphics.setClipRect({ x: 0, y: 0, w: 8 }), TypeError);"
        "t(()=>efx.graphics.setClipRect({ x: 0, y: 0, w: 8, h: 8, radius: 2 }), TypeError);"
        "t(()=>efx.graphics.setClipRect({ x: 0, y: 0, w: '8', h: 8 }), TypeError);"
        "t(()=>efx.graphics.setClipRect({ x: NaN, y: 0, w: 8, h: 8 }), RangeError);"
        "t(()=>efx.graphics.setClipRect({ x: 0, y: 0, w: Infinity, h: 8 }), RangeError);"
        "t(()=>efx.graphics.setClipRect({ x: 0, y: 0, w: -1, h: 8 }), RangeError);"
        "t(()=>efx.graphics.setClipRect({ x: 0, y: 0, w: 8, h: -1 }), RangeError);"
        "efx.graphics.setClipRect({ x: 0, y: 0, w: 0, h: 8 });"
        "efx.graphics.setClipRect(null);";
    REQUIRE(!ok_js(code), "clip validation");
    REQUIRE(rec_count() == 0, "clip validation records nothing");

    const char *snapshot =
        "const r = { x: 10, y: 20, w: 30, h: 40 };"
        "efx.graphics.setClipRect(r);"
        "efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: [100, 100] });"
        "r.x = 1; r.w = 1;" /* the engine copied the rect */
        "efx.graphics.setClipRect({ x: 50, y: 60, w: 7, h: 8 });"
        "efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: [100, 100] });"
        "efx.graphics.setClipRect(null);"
        "efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: [100, 100] });";
    REQUIRE(!ok_js(snapshot), "clip snapshot");
    REQUIRE(rec_count() == 3, "clip record count");
    const efx_record *recs = efx_render_records(NULL);
    REQUIRE(recs[0].u.quad.clip_x == 10 && recs[0].u.quad.clip_y == 20 &&
            recs[0].u.quad.clip_w == 30 && recs[0].u.quad.clip_h == 40,
            "first clip snapshot");
    REQUIRE(recs[1].u.quad.clip_x == 50 && recs[1].u.quad.clip_y == 60 &&
            recs[1].u.quad.clip_w == 7 && recs[1].u.quad.clip_h == 8,
            "second clip snapshot");
    REQUIRE(recs[2].u.quad.clip_x == 0 && recs[2].u.quad.clip_y == 0 &&
            recs[2].u.quad.clip_w == 1024 && recs[2].u.quad.clip_h == 600,
            "null clears the clip");
    end_js();
    return 0;
}

/* F18: setViewport3D validation, snapshots, clear, and screenRay mapping */
static int viewport3d_js(void) {
    const char *code =
        T_HELPER
        "t(()=>efx.graphics.setViewport3D(), TypeError);"
        "t(()=>efx.graphics.setViewport3D(undefined), TypeError);"
        "t(()=>efx.graphics.setViewport3D(5), TypeError);"
        "t(()=>efx.graphics.setViewport3D({ x: 0, y: 0, w: 8 }), TypeError);"
        "t(()=>efx.graphics.setViewport3D({ x: 0, y: 0, w: 8, h: 8, aspect: 2 }), TypeError);"
        "t(()=>efx.graphics.setViewport3D({ x: 0, y: 0, w: '8', h: 8 }), TypeError);"
        "t(()=>efx.graphics.setViewport3D({ x: NaN, y: 0, w: 8, h: 8 }), RangeError);"
        "t(()=>efx.graphics.setViewport3D({ x: 0, y: 0, w: Infinity, h: 8 }), RangeError);"
        "t(()=>efx.graphics.setViewport3D({ x: 0, y: 0, w: -1, h: 8 }), RangeError);"
        "t(()=>efx.graphics.setViewport3D({ x: 0, y: 0, w: 8, h: -1 }), RangeError);"
        "efx.graphics.setViewport3D({ x: 0, y: 0, w: 0, h: 8 });"
        "efx.graphics.setViewport3D(null);";
    REQUIRE(!ok_js(code), "viewport validation");
    REQUIRE(rec_count() == 0, "viewport validation records nothing");

    const char *snapshot =
        T_HELPER
        "const mesh = efx.graphics.createMesh(efx.graphics.createMeshData([{"
        "  positions: [0,0,0, 1,0,0, 0,1,0], indices: [0,1,2] }]));"
        "efx.graphics.setCamera3D([0,0,5], [0,0,0], 60);"
        "const r = { x: 10, y: 20, w: 30, h: 40 };"
        "efx.graphics.setViewport3D(r);"
        "r.x = 1; r.w = 1;"
        "efx.graphics.drawMesh(mesh, { cull: false });"
        "efx.graphics.setViewport3D({ x: 100, y: 120, w: 70, h: 80 });"
        "efx.graphics.drawMesh(mesh, { cull: false });"
        "efx.graphics.setViewport3D(null);"
        "efx.graphics.drawMesh(mesh, { cull: false });"
        "efx.graphics.setViewport3D({ x: 0, y: 0, w: 512, h: 300 });"
        "const c = efx.graphics.screenRay(256, 150);"
        "if (Math.abs(c.direction[0]) > 1e-5 || Math.abs(c.direction[1]) > 1e-5 ||"
        "    c.direction[2] >= 0) throw new Error('viewport center ray');"
        "let emptyThrew = false;"
        "try { efx.graphics.setViewport3D({ x: 0, y: 0, w: 0, h: 10 });"
        "      efx.graphics.screenRay(1, 1); }"
        "catch (e) { if (!(e instanceof Error) || e instanceof TypeError ||"
        "                   e instanceof RangeError) throw e; emptyThrew = true; }"
        "if (!emptyThrew) throw new Error('empty viewport did not throw');"
        "efx.graphics.setViewport3D(null);"
        "mesh.destroy();";
    REQUIRE(!ok_js(snapshot), "viewport snapshot");
    REQUIRE(rec_count() == 3, "viewport record count");
    const efx_record *recs = efx_render_records(NULL);
    REQUIRE(recs[0].u.mesh.viewport.x == 10 &&
            recs[0].u.mesh.viewport.y == 20 &&
            recs[0].u.mesh.viewport.w == 30 &&
            recs[0].u.mesh.viewport.h == 40, "first viewport snapshot");
    REQUIRE(recs[1].u.mesh.viewport.x == 100 &&
            recs[1].u.mesh.viewport.y == 120 &&
            recs[1].u.mesh.viewport.w == 70 &&
            recs[1].u.mesh.viewport.h == 80, "second viewport snapshot");
    REQUIRE(recs[2].u.mesh.viewport.x == 0 &&
            recs[2].u.mesh.viewport.y == 0 &&
            recs[2].u.mesh.viewport.w == 1024 &&
            recs[2].u.mesh.viewport.h == 600, "null restores full viewport");
    end_js();
    return 0;
}

/* validation matrix for size/origin/zero-extent sourceRect */
static int quad_validation(void) {
    const char *code =
        T_HELPER
        "t(() => efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: [10] }), RangeError);"
        "t(() => efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: 'big' }), TypeError);"
        "t(() => efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { origin: [NaN, 0] }), RangeError);"
        "t(() => efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { origin: 'center' }), TypeError);"
        "t(() => efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0,"
        "  { sourceRect: { x: 0, y: 0, w: 0, h: 1 } }), RangeError);"
        "t(() => efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: [4, 4], frobnicate: 1 }), TypeError);";
    REQUIRE(!ok_js(code), "quad validation matrix");
    REQUIRE(rec_count() == 0, "failed calls must record nothing");
    end_js();
    return 0;
}

/* Texture width/height getters: values, whiteTexture, destroyed throws */
static int texture_size_getters(void) {
    const char *code =
        "const img = efx.graphics.createImageData(64, 32, new Uint8Array(64 * 32 * 4));"
        "const tex = efx.graphics.createTexture(img);"
        "if (tex.width !== 64 || tex.height !== 32) throw new Error('texture size');"
        "if (efx.graphics.whiteTexture.width !== 1 || efx.graphics.whiteTexture.height !== 1)"
        "  throw new Error('white texture size');"
        "tex.destroy();"
        "try { tex.width; throw new Error('no'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }"
        "try { efx.graphics.drawQuad(tex, 0, 0); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }";
    REQUIRE(!ok_js(code), "texture size getters");
    end_js();
    return 0;
}

/* camera is snapshotted per record */
static int camera_snapshot(void) {
    const char *code =
        "efx.graphics.setCamera2D({ frame: [640, 480] });"
        "efx.graphics.drawQuad(efx.graphics.whiteTexture, 100, 0, { size: [8, 8] });"
        "efx.graphics.setCamera2D({ frame: [640, 480], x: 370, y: 0 });"
        "efx.graphics.drawQuad(efx.graphics.whiteTexture, 100, 0, { size: [8, 8] });";
    REQUIRE(!ok_js(code), "snippet");
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(r[0].u.quad.m.tx != r[1].u.quad.m.tx, "camera not snapshotted");
    /* second view looks 50 world px right of the first: at zoom 1 the
       recorded quad shifts 50 frame px left (world moves right on screen) */
    REQUIRE(feq(r[1].u.quad.m.tx - r[0].u.quad.m.tx, -50.0f), "camera delta");
    end_js();
    return 0;
}

/* out-of-bounds sourceRect throws RangeError */
static int src_oob(void) {
    REQUIRE(!err_js("efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0,"
                    "  { sourceRect: { x: 0, y: 0, w: 5, h: 5 } });", "oob sourceRect"),
            "oob sourceRect must throw");
    end_js();
    return 0;
}

/* record budget surfaces as a thrown error from JS */
static int budget(void) {
    const char *code =
        "try {"
        "  for (let i = 0; i < 500000; i++) efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0);"
        "  throw new Error('budget not enforced');"
        "} catch (e) { if (!(e instanceof RangeError)) throw e; }";
    REQUIRE(!ok_js(code), "budget RangeError");
    end_js();
    return 0;
}

/* texture resource lifecycle at the JS level */
static int texture_lifecycle(void) {
    const char *code =
        "const img = efx.graphics.createImageData(2, 2, new Uint8Array(16));"
        "const tex = efx.graphics.createTexture(img);"
        "tex.destroy();"
        "tex.destroy();" /* idempotent */
        "try { efx.graphics.drawQuad(tex, 0, 0); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }";
    REQUIRE(!ok_js(code), "texture lifecycle");
    end_js();
    return 0;
}

/* blend snapshot at the JS level */
static int blend_snapshot(void) {
    const char *code =
        "efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: [4, 4] });"
        "efx.graphics.setBlendMode('subtractive');"
        "efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: [4, 4] });";
    REQUIRE(!ok_js(code), "snippet");
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(r[0].u.quad.blend == EFX_BLEND_ALPHA &&
            r[1].u.quad.blend == EFX_BLEND_SUBTRACTIVE, "blend snapshot");
    end_js();
    return 0;
}

/* setClearColor stores through the JS binding */
static int clear_color_js(void) {
    REQUIRE(!ok_js("efx.graphics.setClearColor([0.1, 0.7, 0.3, 1]);"), "snippet");
    float c[4];
    efx_render_clear_color(c);
    REQUIRE(feq(c[0], 0.1f) && feq(c[1], 0.7f) && feq(c[2], 0.3f) &&
            feq(c[3], 1.0f), "clear color not stored");
    end_js();
    return 0;
}

/* default camera: frame == viewport, identity view */
static int default_camera(void) {
    REQUIRE(!ok_js("efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, { size: [4, 4] });"),
            "snippet");
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(r[0].u.quad.frame_w == 1024 && r[0].u.quad.frame_h == 600 &&
            feq(r[0].u.quad.m.a, 1) && feq(r[0].u.quad.m.tx, 0) &&
            feq(r[0].u.quad.m.ty, 0), "default camera");
    end_js();
    return 0;
}

/* explicit lifecycle hooks: registration order, dt, unsubscribe, sugar */
static int hooks_registration(void) {
    const char *code =
        "globalThis.__hooksLog = [];"
        "try { efx.registerUpdateHook(123); __hooksLog.push('NO-THROW'); }"
        "catch (e) { __hooksLog.push('typeerror:' + (e instanceof TypeError)); }"
        "globalThis.__off = efx.registerUpdateHook(function (dt) {"
        "  __hooksLog.push('uA:' + (typeof dt === 'number' && isFinite(dt))); });"
        "efx.registerUpdateHook(function () { __hooksLog.push('uB'); });"
        "efx.registerRenderHook(function () { __hooksLog.push('r'); });"
        "globalThis.update = function (dt) {"
        "  __hooksLog.push('gU:' + (typeof dt === 'number' && isFinite(dt))); };"
        "globalThis.render = function () { __hooksLog.push('gR'); };";
    REQUIRE(!ok_js(code), "hooks snippet");
    int has_update = 0;
    int has_render = 0;
    efx_runtime_pick_hooks(g_rt, &has_update, &has_render);
    REQUIRE(has_update && has_render, "sugar hooks not picked up");
    REQUIRE(efx_runtime_call_hook(g_rt, 1, 0.5) == EFX_HOOK_OK &&
            efx_runtime_call_hook(g_rt, 0, 0.5) == EFX_HOOK_OK,
            "hook dispatch returned an error");
    /* unsubscribe is idempotent and removes the first hook */
    REQUIRE(efx_runtime_eval_string(g_rt, "unsub", "__off(); __off();") == 0,
            "unsubscribe snippet");
    REQUIRE(efx_runtime_call_hook(g_rt, 1, 0.25) == EFX_HOOK_OK,
            "post-unsubscribe dispatch");
    const char *want =
        "typeerror:true|uA:true|uB|gU:true|r|gR|uB|gU:true";
    char verify[512];
    snprintf(verify, sizeof(verify),
             "if (__hooksLog.join('|') !== '%s')"
             "  throw new Error('hook order: ' + __hooksLog.join('|'));",
             want);
    REQUIRE(efx_runtime_eval_string(g_rt, "verify", verify) == 0,
            "hook order/dt mismatch");
    end_js();
    return 0;
}


/* ------------------------------------------------------------------ F3 */

/* createMeshData: batch + shorthand, surfaceCount, validation matrix */
static int meshdata_js(void) {
    const char *code =
        "const P = [0,0,0, 1,0,0, 0,1,0];"
        "const md = efx.graphics.createMeshData(["
        "    { positions: P, normals: P, uvs: [0,0, 1,0, 0,1],"
        "      colors: [1,0,0,1, 0,1,0,1, 0,0,1,1], indices: [0,1,2] },"
        "    { positions: P },"
        "  ]);"
        "if (md.surfaceCount !== 2) throw new Error('surfaceCount');"
        "const one = efx.graphics.createMeshData([{ positions: P, indices: [0,1,2] }]);"
        "if (one.surfaceCount !== 1) throw new Error('shorthand');"
        T_HELPER
        "t(() => efx.graphics.createMeshData(), TypeError);"
        "t(() => efx.graphics.createMeshData({ positions: P }), TypeError);"
        "t(() => efx.graphics.createMeshData([]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: [0,0,0] }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: [0,0,0, 1,0,1] }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, indices: [0,1,3] }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, indices: [0,1] }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, frobnicate: 1 }]), TypeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P }], []), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: ['a',0,0, 1,0,0, 0,1,0] }]), TypeError);"
        "t(() => efx.graphics.createMeshData([{ positions: [NaN,0,0, 1,0,0, 0,1,0] }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, normals: [0,0,1] }]), RangeError);"
        "one.destroy();"
        "try { one.surfaceCount; throw new Error('no'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }";
    REQUIRE(!ok_js(code), "meshdata js");
    end_js();
    return 0;
}

/* 17 surfaces: RangeError cap */
static int meshdata_cap_js(void) {
    const char *code =
        "const P = [0,0,0, 1,0,0, 0,1,0];"
        "const S = [];"
        "for (let i = 0; i < 17; i++) S.push({ positions: P, indices: [0,1,2] });"
        "try { efx.graphics.createMeshData(S); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof RangeError)) throw e; }"
        "S.pop();"
        "if (efx.graphics.createMeshData(S).surfaceCount !== 16)"
        "  throw new Error('16 must be accepted');";
    REQUIRE(!ok_js(code), "meshdata cap");
    end_js();
    return 0;
}

/* image heightfield (image-heightfield): wire build, draw, material
 * binding, region/step, and the full error taxonomy (bag validation in the
 * prelude; degenerate-after-clamp in the wire where the clamp happens) */
static int heightfield_js(void) {
    const char *code =
        "const W = 8, H = 8;"
        "const px = new Uint8Array(W * H * 4);"
        "for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {"
        "  const o = (y * W + x) * 4, v = x * 32;"
        "  px[o] = v; px[o + 1] = v; px[o + 2] = v; px[o + 3] = 255;"
        "}"
        "const img = efx.graphics.createImageData(W, H, px);"
        "const md = efx.graphics.makeHeightfield(img);"
        "if (md.surfaceCount !== 1) throw new Error('surfaceCount');"
        "const mesh = efx.graphics.createMesh(md);"
        "efx.graphics.setCamera3D([0, 2, 5], [0, 0, 0], 60);"
        "efx.graphics.drawMesh(mesh);"
        "mesh.destroy();"
        /* material binding + region/step variant (2x2 samples) */
        "const md2 = efx.graphics.makeHeightfield(img, {"
        "  region: [2, 2, 4, 4], step: 2, height: 3, size: 8,"
        "  material: { diffuse: { color: [1, 0.5, 0.25, 1] } } });"
        "if (md2.surfaceCount !== 1) throw new Error('region surfaceCount');"
        "const mesh2 = efx.graphics.createMesh(md2);"
        "efx.graphics.drawMesh(mesh2);"
        "mesh2.destroy();"
        T_HELPER
        /* the image argument */
        "t(() => efx.graphics.makeHeightfield(), TypeError);"
        "t(() => efx.graphics.makeHeightfield(42), TypeError);"
        "t(() => efx.graphics.makeHeightfield({}), TypeError);"
        "const dead = efx.graphics.createImageData(4, 4, new Uint8Array(64));"
        "dead.destroy();"
        "t(() => efx.graphics.makeHeightfield(dead), TypeError);"
        /* the option bag */
        "t(() => efx.graphics.makeHeightfield(img, 'x'), TypeError);"
        "t(() => efx.graphics.makeHeightfield(img, { frobnicate: 1 }), TypeError);"
        "t(() => efx.graphics.makeHeightfield(img, { region: [0, 0, 4] }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { region: [0.5, 0, 4, 4] }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { region: [-1, 0, 4, 4] }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { region: [0, 0, 0, 4] }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { step: 0 }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { step: 1.5 }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { size: 0 }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { height: Infinity }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { material: 42 }), TypeError);"
        /* degenerate after clamping: checked in the wire */
        "t(() => efx.graphics.makeHeightfield(img, { region: [8, 0, 4, 4] }), RangeError);"
        "t(() => efx.graphics.makeHeightfield(img, { region: [0, 0, 1, 4] }), RangeError);"
        "img.destroy();";
    REQUIRE(!ok_js(code), "heightfield js");
    end_js();
    return 0;
}

/* createMesh + drawMesh: upload, whole-mesh record, validation */
static int mesh_js(void) {
    const char *code =
        "const P = [0,0,0, 1,0,0, 0,1,0];"
        "const md = efx.graphics.createMeshData([{ positions: P, indices: [0,1,2] }]);"
        "const mesh = efx.graphics.createMesh(md);"
        "if (mesh.surfaceCount !== 1) throw new Error('mesh surfaceCount');"
        "md.destroy();" /* Mesh is a copy */
        "if (mesh.surfaceCount !== 1) throw new Error('after source destroy');"
        "efx.graphics.setCamera3D([0, 2, 5], [0, 0, 0], 60);"
        "efx.graphics.drawMesh(mesh, { transform: [1,0,0,0, 0,1,0,0, 0,0,1,0, 1,2,3,1],"
        "  color: [0.5, 0.25, 1, 1] });"
        T_HELPER
        "t(() => efx.graphics.drawMesh(), TypeError);"
        "t(() => efx.graphics.drawMesh({}), TypeError);"
        "t(() => efx.graphics.drawMesh(null), TypeError);"
        "t(() => efx.graphics.drawMesh(mesh, 5), TypeError);"
        "t(() => efx.graphics.drawMesh(mesh, { mesh }), TypeError);"
        "t(() => efx.graphics.drawMesh(mesh, { transform: [1,0,0,0, 0,1,0,0, 0,0,1,0, 1,2,3] }), RangeError);"
        "t(() => efx.graphics.drawMesh(mesh, { transform: [1,0,0,0, 0,1,0,0, 0,0,1,0, 1,2,3,'x',1] }), TypeError);"
        "t(() => efx.graphics.drawMesh(mesh, { color: [1, 0, 1, 0.5, 0.5] }), RangeError);"
        "t(() => efx.graphics.drawMesh(mesh, { frobnicate: 1 }), TypeError);"
        "const t2 = efx.graphics.createTexture("
        "  efx.graphics.createImageData(2, 2, new Uint8Array(16)));"
        "t2.destroy();"
        "efx.graphics.drawMesh(mesh);"
        "mesh.destroy(); mesh.destroy();" /* idempotent */
        "t(() => efx.graphics.drawMesh(mesh), TypeError);"
        "try { mesh.surfaceCount; throw new Error('no'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }";
    REQUIRE(!ok_js(code), "mesh js");
    /* records: first drawMesh with explicit args, throws record nothing,
       second with defaults */
    const efx_record *r = efx_render_records(NULL);
    int n = rec_count();
    REQUIRE(n == 2, "mesh record count");
    REQUIRE(r[0].type == EFX_RECORD_MESH && r[1].type == EFX_RECORD_MESH,
            "mesh record type");
    REQUIRE(feq(r[0].u.mesh.transform[12], 1) &&
            feq(r[0].u.mesh.transform[13], 2) &&
            feq(r[0].u.mesh.transform[14], 3), "mesh transform");
    REQUIRE(feq(r[0].u.mesh.color[1], 0.25f), "mesh tint");
    float pos[3], target[3], fov, nearz, farz;
    efx_render_camera3d(pos, target, &fov, &nearz, &farz);
    REQUIRE(feq(r[0].u.mesh.camera.pos[2], 5) && feq(r[0].u.mesh.camera.fov, 60),
            "mesh camera snapshot");
    REQUIRE(feq(r[1].u.mesh.transform[0], 1) &&
            feq(r[1].u.mesh.transform[12], 0), "mesh default identity");
    REQUIRE(feq(r[1].u.mesh.color[3], 1), "mesh default tint");
    end_js();
    return 0;
}

/* mesh bounds + frustum culling through the JS surface: the bounds query,
 * the createMeshData { bounds } override, cull validation, and the
 * record-level cull outcomes (mesh frustum culling, ADR 0065) */
static int mesh_cull_js(void) {
    /* outcomes: camera at [0,0,10] fov 60, viewport 1024x600 (aspect 1.707):
       half-width 9.85 at the z=0 plane */
    REQUIRE(!ok_js(
        "const P = [0,0,0, 1,0,0, 0,1,0];"
        "const md = efx.graphics.createMeshData([{ positions: P, indices: [0,1,2] }]);"
        "const mesh = efx.graphics.createMesh(md);"
        "const b = mesh.bounds;"
        "if (b.min[0] !== 0 || b.min[2] !== 0 || b.max[0] !== 1 || b.max[1] !== 1)"
        "  throw new Error('bounds values');"
        "if (b.center[0] !== 0.5 || b.center[1] !== 0.5 || b.center[2] !== 0)"
        "  throw new Error('bounds center');"
        "if (Math.abs(b.radius - Math.SQRT1_2) > 1e-6) throw new Error('bounds radius');"
        "efx.graphics.setCamera3D([0, 0, 10], [0, 0, 0], 60);"
        "function T(x, y, z) { return [1,0,0,0, 0,1,0,0, 0,0,1,0, x,y,z,1]; }"
        "efx.graphics.drawMesh(mesh, { transform: T(15, 0, 0) });"  /* culled */
        "efx.graphics.drawMesh(mesh, { transform: T(9, 0, 0) });"   /* straddles */
        "efx.graphics.drawMesh(mesh, { transform: T(0, 0, 50) });"  /* behind */
        "efx.graphics.drawMesh(mesh, { transform: T(15, 0, 0), cull: false });"
        ), "mesh cull outcomes");
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(rec_count() == 2, "cull record count");
    REQUIRE(r[0].u.mesh.transform[12] == 9, "straddle record first");
    REQUIRE(r[1].u.mesh.transform[12] == 15, "cull=false record second");
    end_js();

    /* the bounds override + the validation matrix */
    REQUIRE(!ok_js(
        "const P = [0,0,0, 1,0,0, 0,1,0];"
        "function mk(o) { return efx.graphics.createMeshData("
        "  [{ positions: P, indices: [0,1,2] }], null, o); }"
        "const md = mk({ bounds: { min: [0,0,0], max: [10,10,10] } });"
        "const mesh = efx.graphics.createMesh(md);"
        "if (mesh.bounds.max[2] !== 10) throw new Error('override bounds');"
        "if (mesh.bounds.radius === 0) throw new Error('override radius');"
        T_HELPER
        "t(() => mk(5), TypeError);"
        "t(() => mk({ frobnicate: 1 }), TypeError);"
        "t(() => mk({ bounds: 5 }), TypeError);"
        "t(() => mk({ bounds: { min: [0,0] } }), TypeError);"
        "t(() => mk({ bounds: { min: [0,0,0] } }), TypeError);"
        "t(() => mk({ bounds: { min: [0,0], max: [1,1,1] } }), RangeError);"
        "t(() => mk({ bounds: { min: [0,0,'x'], max: [1,1,1] } }), RangeError);"
        "t(() => mk({ bounds: { min: [0,0,Infinity], max: [1,1,1] } }), RangeError);"
        "t(() => mk({ bounds: { min: 0, max: [1,1,1] } }), TypeError);"
        "t(() => efx.graphics.drawMesh(mesh, { cull: 1 }), TypeError);"
        "mesh.destroy();"
        "t(() => mesh.bounds, TypeError);"
        ), "mesh bounds override validation");
    end_js();
    return 0;
}

/* setCamera3D: defaults, validation, separate from the 2D camera */
static int camera3d_js(void) {
    const char *code =
        "efx.graphics.setCamera3D([0, 1, 4], [0, 0, 0], 90);"
        T_HELPER
        "t(() => efx.graphics.setCamera3D(), TypeError);"
        "t(() => efx.graphics.setCamera3D(undefined, [0,0,0], 60), TypeError);"
        "t(() => efx.graphics.setCamera3D([0,0,0], [0,0,0], 'wide'), TypeError);"
        "t(() => efx.graphics.setCamera3D([0,0,0], [0,0,0], 60, { frobnicate: 1 }), TypeError);"
        "efx.graphics.setCamera3D([0, 0, 2], [0, 0, 0], 45);"
        /* defaults accepted for near/far */
        "efx.graphics.setCamera3D([0, 0, 2], [0, 0, 0], 45, { near: 0.5, far: 50 });";
    REQUIRE(!ok_js(code), "camera3d js");
    float pos[3], target[3], fov, nearz, farz;
    efx_render_camera3d(pos, target, &fov, &nearz, &farz);
    REQUIRE(feq(pos[2], 2) && feq(fov, 45), "camera3d state");
    REQUIRE(feq(nearz, 0.5f) && feq(farz, 50.0f), "camera3d near/far");
    end_js();
    return 0;
}

/* F4a: lights + per-surface materials through the real JS runtime */
static int f4a_js(void) {
    const char *code =
        "efx.graphics.setLight(0, { pos: [3,4,2], color: [1,0.95,0.9,1], range: 20 });"
        "efx.graphics.setDirectionalLight({ dir: [-0.5,-1,-0.3], color: [0.2,0.25,0.35,1] });"
        "efx.graphics.setShadows(true);"
        "efx.graphics.setAmbientLight([0.1,0.2,0.3,1]);"
        "const P=[0,0,0, 1,0,0, 0,1,0];"
        "const M={ ambient:{color:[0.05,0.05,0.05,1]},"
        "  diffuse:{color:[0.8,0.3,0.2,1]},"
        "  specular:{color:[1,1,1,1], shininess:64},"
        "  emissive:{color:[0,0,0,1]} };"
        "const md=efx.graphics.createMeshData("
        "  [{positions:P, indices:[0,1,2]}], [M]);"
        "const mesh=efx.graphics.createMesh(md);"
        "mesh.setSurfaceMaterial( 0, { diffuse:{color:[0.1,0.2,0.3,1]} });"
        "efx.graphics.setCamera3D([0,2,5], [0,0,0], 60);"
        "efx.graphics.drawMesh(mesh);"
        "efx.graphics.setAmbientLight([0.9,0.8,0.7,1]);"
        T_HELPER
        "t(()=>efx.graphics.setAmbientLight(), TypeError);"
        "t(()=>efx.graphics.setAmbientLight([0.1,0.2]), RangeError);"
        "t(()=>efx.graphics.setAmbientLight('blue'), TypeError);"
        "t(()=>efx.graphics.setShadows(), TypeError);"
        "t(()=>efx.graphics.setShadows(1), TypeError);"
        "t(()=>efx.graphics.setLight(4,{pos:[0,0,0],color:[1,1,1,1]}), RangeError);"
        "t(()=>efx.graphics.setLight(0,{color:[1,1,1,1]}), TypeError);"
        "t(()=>efx.graphics.setLight(0,{pos:[0,0,0],color:[1,1,1,1],range:-1}), RangeError);"
        "t(()=>efx.graphics.setDirectionalLight({dir:[0,0,0],color:[1,1,1,1]}), TypeError);"
        "t(()=>mesh.setSurfaceMaterial( 1, M), RangeError);"
        "t(()=>mesh.setSurfaceMaterial( 0, {diffuse:{color:[1,1,1,1],map:1}}), TypeError);"
        "t(()=>efx.graphics.createMeshData([{positions:P}], []), RangeError);"
        "t(()=>efx.graphics.createMeshData([{positions:P}], [{specular:{color:[1,1,1,1],shininess:0}}]), RangeError);"
        "efx.graphics.setAmbientLight(null);"
        "mesh.destroy(); md.destroy();";
    REQUIRE(!ok_js(code), "f4a js");
    REQUIRE(efx_render_shadows(), "shadow state set from js");
    const efx_record *r = efx_render_records(NULL);
    int n = rec_count();
    REQUIRE(n == 1 && r[0].type == EFX_RECORD_MESH, "f4a record");
    REQUIRE(r[0].u.mesh.lights.points[0].enabled, "point light snapshot");
    REQUIRE(feq(r[0].u.mesh.lights.points[0].range, 20),
            "light range snapshot");
    REQUIRE(r[0].u.mesh.lights.directional.enabled, "directional snapshot");
    REQUIRE(feq(r[0].u.mesh.lights.ambient[0], 0.1f) &&
                feq(r[0].u.mesh.lights.ambient[1], 0.2f) &&
                feq(r[0].u.mesh.lights.ambient[2], 0.3f),
            "scene ambient snapshot and invalid-call atomicity");
    efx_light_set ls;
    efx_render_lights(&ls);
    REQUIRE(feq(ls.ambient[0], 0) && feq(ls.ambient[1], 0) &&
                feq(ls.ambient[2], 0),
            "setAmbientLight(null) disables");
    end_js();
    return 0;
}

/* F4b: per-channel maps + alphaMask parse, validation, and retention across
 * a destroyed-but-bound texture (desktop binding) */
static int f4b_js(void) {
    const char *code =
        "const img=efx.graphics.createImageData(1,1,"
        "  new Uint8Array([255,255,255,255]));"
        "const tex=efx.graphics.createTexture(img);"
        "const P=[0,0,0, 1,0,0, 0,1,0];"
        "const M={ diffuse:{color:[0.8,0.8,0.8,1], map:tex},"
        "  specular:{color:[1,1,1,1], shininess:32, map:tex},"
        "  alphaMask:tex };"
        "const md=efx.graphics.createMeshData(["
        "  {positions:P, uvs:[0,0, 1,0, 0,1], uvs1:[0,0, 1,0, 0,1],"
        "   indices:[0,1,2]}],"
        "  [M]);"
        "const mesh=efx.graphics.createMesh(md);"
        "const md2=efx.graphics.createMeshData([{positions:P,"
        "  uvs1:[0,0, 1,0, 0,1], indices:[0,1,2]}]);"
        "efx.graphics.setCamera3D([0,0,5], [0,0,0], 60);"
        "efx.graphics.drawMesh(mesh);"
        "mesh.setSurfaceMaterial(0,{ambient:{map:tex, mapChannel:'r',"
        "  strength:0.5, uvSet:1}});"
        T_HELPER
        "t(()=>mesh.setSurfaceMaterial(0,{ambient:{}}), TypeError);"
        "t(()=>mesh.setSurfaceMaterial(0,{ambient:{map:tex,mapChannel:'g'}}), TypeError);"
        "t(()=>mesh.setSurfaceMaterial(0,{ambient:{map:tex,strength:2}}), RangeError);"
        "t(()=>mesh.setSurfaceMaterial(0,{ambient:{map:tex,uvSet:2}}), RangeError);"
        "t(()=>mesh.setSurfaceMaterial(0,{ambient:{color:[1,1,1,1],strength:0.5}}), TypeError);"
        "tex.destroy();"                 /* retained by the bound map */
        "efx.graphics.drawMesh(mesh);"        /* still renders (no throw) */
        "t(()=>mesh.setSurfaceMaterial(0,{diffuse:{color:[1,1,1,1],map:tex}}), TypeError);"
        "t(()=>mesh.setSurfaceMaterial(0,{diffuse:{color:[1,1,1,1],map:1}}), TypeError);"
        "t(()=>mesh.setSurfaceMaterial(0,{alphaMask:5}), TypeError);"
        "t(()=>mesh.setSurfaceMaterial(0,{diffuse:{color:[1,1,1,1],frob:1}}), TypeError);"
        "md.destroy(); md2.destroy();";
    REQUIRE(!ok_js(code), "f4b js");
    REQUIRE(rec_count() >= 2, "f4b records");
    const efx_record *rec = efx_render_records(NULL);
    efx_material mat;
    REQUIRE(rec_count() == 2, "f4b two draws");
    REQUIRE(efx_render_mesh_surface_material(rec[1].u.mesh.mesh, 0, &mat) == 1,
            "ambient map options bound");
    REQUIRE(mat.ambient_map_channel == 1 &&
                feq(mat.ambient_map_strength, 0.5f) &&
                mat.ambient_map_uv == 1,
            "ambient map options snapshot");
    end_js();
    return 0;
}

/* unlit material flag + drawMesh depthWrite + inverted primitives */
static int unlit_depth_js(void) {
    const char *code =
        "const P=[0,0,0, 1,0,0, 0,1,0];"
        "const M={ diffuse:{color:[0.5,0.6,0.7,1]}, unlit:true };"
        "const md=efx.graphics.createMeshData([{positions:P, indices:[0,1,2]}], [M]);"
        "const mesh=efx.graphics.createMesh(md);"
        "efx.graphics.setCamera3D([0,2,5], [0,0,0], 60);"
        "efx.graphics.drawMesh(mesh);"                         /* default depth write */
        "efx.graphics.drawMesh(mesh, { depthWrite: false });"  /* test only */
        T_HELPER
        "t(()=>mesh.setSurfaceMaterial(0,{unlit:1}), TypeError);"
        "t(()=>mesh.setSurfaceMaterial(0,{unlit:'yes'}), TypeError);"
        "t(()=>efx.graphics.drawMesh(mesh,{depthWrite:1}), TypeError);"
        "t(()=>efx.graphics.drawMesh(mesh,{depthWrite:null}), TypeError);"
        "t(()=>efx.graphics.makeCube({inverted:1}), TypeError);"
        "t(()=>efx.graphics.makeSphere({inverted:'no'}), TypeError);"
        "const invCube=efx.graphics.createMesh(efx.graphics.makeCube({inverted:true}));"
        "if(invCube.surfaceCount!==1) throw new Error('inverted cube');"
        "const invSphere=efx.graphics.createMesh(efx.graphics.makeSphere({inverted:true}));"
        "if(invSphere.surfaceCount!==1) throw new Error('inverted sphere');"
        "invCube.destroy(); invSphere.destroy();"
        "globalThis.__efxKeep = mesh;" /* keep alive for the C-side record check */
        "md.destroy();";
    REQUIRE(!ok_js(code), "unlit/depth js");
    const efx_record *r = efx_render_records(NULL);
    int n = rec_count();
    REQUIRE(n == 2, "unlit/depth record count");
    REQUIRE(r[0].type == EFX_RECORD_MESH && r[1].type == EFX_RECORD_MESH,
            "unlit/depth record type");
    efx_material mat;
    REQUIRE(efx_render_mesh_surface_material(r[0].u.mesh.mesh, 0, &mat) == 1,
            "unlit material bound");
    REQUIRE(mat.unlit == 1, "unlit flag snapshot");
    REQUIRE(r[0].u.mesh.depth_write == 1, "default depth write on");
    REQUIRE(r[1].u.mesh.depth_write == 0, "depthWrite false snapshot");
    end_js();
    return 0;
}

/* add-toon-shading: material wire/direct parsing, defaults, validation
 * atomicity, snapshot fields, and unlit precedence data */
static int toon_material_js(void) {
    const char *code =
        "const P=[0,0,0, 1,0,0, 0,1,0];"
        "const A={ diffuse:{color:[1,0.5,0.25,1]}, toon:{} };"
        "const B={ diffuse:{color:[0.2,0.4,0.6,1]},"
        "  toon:{threshold:0.4,softness:0} };"
        "const mdA=efx.graphics.createMeshData("
        "  [{positions:P, indices:[0,1,2]}, {positions:P, indices:[0,1,2]}],"
        "  [A,B]);"
        "const meshA=efx.graphics.createMesh(mdA);"
        "const mdB=efx.graphics.createMeshData([{positions:P, indices:[0,1,2]}],"
        "  [{unlit:true,toon:{}}]);"
        "const meshB=efx.graphics.createMesh(mdB);"
        "const mdC=efx.graphics.createMeshData([{positions:P, indices:[0,1,2]}],"
        "  [{toon:{threshold:0.7,softness:0.2}}]);"
        "const meshC=efx.graphics.createMesh(mdC);"
        "efx.graphics.setCamera3D([0,0,5],[0,0,0],60);"
        "efx.graphics.drawMesh(meshA);"
        "efx.graphics.drawMesh(meshB);"
        "efx.graphics.drawMesh(meshC);"
        T_HELPER
        "t(()=>meshA.setSurfaceMaterial(0,{toon:1}), TypeError);"
        "t(()=>meshA.setSurfaceMaterial(0,{toon:{threshold:'0.5'}}), TypeError);"
        "t(()=>meshA.setSurfaceMaterial(0,{toon:{threshold:2}}), RangeError);"
        "t(()=>meshA.setSurfaceMaterial(0,{toon:{softness:-0.1}}), RangeError);"
        "t(()=>meshA.setSurfaceMaterial(0,{toon:{unknown:1}}), TypeError);"
        "t(()=>efx.graphics.createMeshData([{positions:P,indices:[0,1,2]}],"
        "  [{toon:{threshold:2}}]), RangeError);"
        "globalThis.__efxKeep=[meshA,meshB,meshC];"
        "mdA.destroy(); mdB.destroy(); mdC.destroy();";
    REQUIRE(!ok_js(code), "toon material js");
    REQUIRE(rec_count() == 3, "toon material records");
    const efx_record *r = efx_render_records(NULL);
    efx_material mat;
    REQUIRE(efx_render_mesh_surface_material(r[0].u.mesh.mesh, 0, &mat) == 1,
            "toon wire defaults bound");
    REQUIRE(mat.toon_enabled == 1 && feq(mat.toon_threshold, 0.5f) &&
                feq(mat.toon_softness, 0.05f),
            "toon {} defaults");
    REQUIRE(efx_render_mesh_surface_material(r[0].u.mesh.mesh, 1, &mat) == 1,
            "toon wire explicit bound");
    REQUIRE(mat.toon_enabled == 1 && feq(mat.toon_threshold, 0.4f) &&
                feq(mat.toon_softness, 0.0f),
            "toon wire explicit values");
    REQUIRE(efx_render_mesh_surface_material(r[1].u.mesh.mesh, 0, &mat) == 1,
            "unlit+toon bound");
    REQUIRE(mat.unlit == 1 && mat.toon_enabled == 1 &&
                feq(mat.toon_threshold, 0.5f) &&
                feq(mat.toon_softness, 0.05f),
            "unlit+toon accepted with defaults");
    REQUIRE(efx_render_mesh_surface_material(r[2].u.mesh.mesh, 0, &mat) == 1,
            "toon rebind bound");
    REQUIRE(mat.toon_enabled == 1 && feq(mat.toon_threshold, 0.7f) &&
                feq(mat.toon_softness, 0.2f),
            "toon direct values");
    /* invalid calls above bound nothing: surface 0 still has the defaults */
    REQUIRE(efx_render_mesh_surface_material(r[0].u.mesh.mesh, 0, &mat) == 1 &&
                feq(mat.toon_threshold, 0.5f) &&
                feq(mat.toon_softness, 0.05f),
            "toon invalid calls are atomic");
    end_js();
    return 0;
}

/* F5a: render targets through the JS bindings — lifecycle, validation,
 * redirection errors, texture coercion in drawQuad and material maps */
static int f5a_js(void) {
    const char *code =
        T_HELPER
        /* validation matrix */
        "t(()=>efx.graphics.createRenderTarget(undefined,8), TypeError);"
        "t(()=>efx.graphics.createRenderTarget(0,8), RangeError);"
        "t(()=>efx.graphics.createRenderTarget(8,10.5), RangeError);"
        "t(()=>efx.graphics.createRenderTarget(8,4097), RangeError);"
        /* lifecycle + query properties */
        "const rt=efx.graphics.createRenderTarget(256,128);"
        "if(rt.width!==256||rt.height!==128) throw new Error('size');"
        "rt.destroy(); rt.destroy();"
        "t(()=>rt.width, TypeError);"
        /* coercion: an RT drives drawQuad size derivation + sourceRect */
        "const live=efx.graphics.createRenderTarget(64,32);"
        "efx.graphics.drawQuad(live,0,0);"
        "efx.graphics.drawQuad(live,0,0,{sourceRect:{x:0,y:0,w:16,h:16}});"
        "t(()=>efx.graphics.drawQuad(live,0,0,{sourceRect:{x:0,y:0,w:65,h:4}}), RangeError);"
        "t(()=>efx.graphics.drawQuad({},0,0), TypeError);"
        /* redirection: records land, nesting/balance throw */
        "efx.graphics.beginRenderTarget(live);"
        "efx.graphics.drawQuad(efx.graphics.whiteTexture,0,0);"
        "t(()=>efx.graphics.beginRenderTarget(live), TypeError);"
        "t(()=>efx.graphics.drawQuad(live,0,0), TypeError);" /* feedback */
        "efx.graphics.endRenderTarget();"
        "t(()=>efx.graphics.endRenderTarget(), TypeError);"
        "t(()=>efx.graphics.beginRenderTarget({}), TypeError);"
        /* material maps accept a live RT, reject a destroyed one */
        "const mesh=efx.graphics.createMesh(efx.graphics.createMeshData(["
        "  {positions:[0,0,0, 1,0,0, 0,1,0], uvs:[0,0, 1,0, 0,1], indices:[0,1,2]}]));"
        "efx.graphics.setCamera3D([0,0,5],[0,0,0],60);"
        "mesh.setSurfaceMaterial(0,{diffuse:{color:[1,1,1,1],map:live}});"
        "efx.graphics.drawMesh(mesh);"
        "efx.graphics.beginRenderTarget(live);"
        "t(()=>efx.graphics.drawMesh(mesh), TypeError);" /* mesh feedback */
        "efx.graphics.endRenderTarget();"
        "const dead=efx.graphics.createRenderTarget(8,8);"
        "dead.destroy();"
        "t(()=>mesh.setSurfaceMaterial(0,{diffuse:{color:[1,1,1,1],map:dead}}), TypeError);"
        "t(()=>efx.graphics.beginRenderTarget(dead), TypeError);"
        "mesh.destroy(); live.destroy();";
    REQUIRE(!ok_js(code), "f5a js");
    /* records: drawQuad(rt) x2, BEGIN, white quad, END, mesh, BEGIN, END */
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    REQUIRE(count >= 6, "f5a record count");
    /* size derivation from the target extent (64x32) */
    REQUIRE(feq(recs[0].u.quad.w, 64) && feq(recs[0].u.quad.h, 32),
            "rt size derivation");
    REQUIRE(feq(recs[1].u.quad.w, 16) && feq(recs[1].u.quad.h, 16),
            "src extent derivation");
    /* each BEGIN record snapshots the frame's clear color (default black) */
    int begins = 0;
    for (int i = 0; i < count; i++) {
        if (recs[i].type == EFX_RECORD_BEGIN_TARGET) {
            REQUIRE(feq(recs[i].u.begin_target.clear[3], 1.0f),
                    "clear snapshot alpha");
            begins++;
        }
    }
    REQUIRE(begins == 2, "begin record count");
    end_js();
    return 0;
}

static int f5b_js(void) {
    const char *matrix =
        T_HELPER
        "t(()=>efx.graphics.setPostEffects('x'), TypeError);"
        "t(()=>efx.graphics.setPostEffects([1]), TypeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'vortex'}]), TypeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'blur',radius:0}]), RangeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'blur',radius:65}]), RangeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'blur',radius:'x'}]), TypeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'blur',frob:1}]), TypeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'bloom',strength:1.5}]), RangeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'colorFilter',tint:[1,1]}]), RangeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'blur',mix:2}]), RangeError);"
        "t(()=>efx.graphics.setPostEffects(new Array(9).fill({effect:'blur'})), RangeError);"
        "t(()=>efx.graphics.setRenderScale(0), RangeError);"
        "t(()=>efx.graphics.setRenderScale(2.5), RangeError);"
        "t(()=>efx.graphics.setRenderScale('x'), TypeError);"
        "t(()=>efx.graphics.setRenderScale(1,{filter:'bogus'}), TypeError);"
        "t(()=>efx.graphics.setRenderScale(1,{frob:1}), TypeError);"
        /* atomicity: a failed set leaves the previous chain */
        "efx.graphics.setPostEffects([{effect:'blur',radius:5,mix:0.25}]);"
        "t(()=>efx.graphics.setPostEffects([{effect:'nope'}]), TypeError);"
        "t(()=>efx.graphics.setPostEffects([{effect:'blur',radius:0}]), RangeError);"
        /* snapshot: later mutation of the entry must not change the chain */
        "const entry={effect:'blur',radius:3,mix:0.5};"
        "efx.graphics.setPostEffects([entry]);"
        "entry.radius=60; entry.mix=0.1; entry.effect='bloom';";
    REQUIRE(!ok_js(matrix), "f5b js matrix");
    efx_post_entry got[EFX_POST_MAX_ENTRIES];
    int n = 0;
    efx_render_post_effects(got, &n);
    if (n != 1 || got[0].effect != EFX_POST_BLUR)
        return fail("chain atomicity");
    if (!feq(got[0].u.blur.radius, 3.0f) || !feq(got[0].mix, 0.5f))
        return fail("chain snapshot");
    end_js();

    /* defaults are neutral and the chain persists across frames */
    REQUIRE(!ok_js("efx.graphics.setPostEffects([{effect:'colorFilter'}]);"),
            "f5b js defaults");
    efx_render_post_effects(got, &n);
    if (n != 1 || got[0].effect != EFX_POST_COLOR_FILTER)
        return fail("colorFilter stored");
    if (!feq(got[0].u.color_filter.brightness, 1.0f) ||
        !feq(got[0].u.color_filter.contrast, 1.0f) ||
        !feq(got[0].u.color_filter.saturation, 1.0f) ||
        !feq(got[0].u.color_filter.tint[0], 1.0f) ||
        !feq(got[0].u.color_filter.tint[3], 1.0f) || !feq(got[0].mix, 1.0f))
        return fail("colorFilter defaults");
    efx_render_begin_frame(); /* next frame: plain engine state persists */
    efx_render_post_effects(got, &n);
    if (n != 1) return fail("chain did not persist across frames");
    efx_render_end_frame();
    end_js();

    /* null and [] both clear */
    REQUIRE(!ok_js("efx.graphics.setPostEffects([{effect:'bloom'}]);efx.graphics.setPostEffects(null);"),
            "f5b js null clear");
    efx_render_post_effects(got, &n);
    if (n != 0) return fail("null did not clear");
    end_js();
    REQUIRE(!ok_js("efx.graphics.setPostEffects([{effect:'bloom'}]);efx.graphics.setPostEffects([]);"),
            "f5b js empty clear");
    efx_render_post_effects(got, &n);
    if (n != 0) return fail("[] did not clear");
    end_js();

    /* render scale persists and a rejected call leaves it in effect */
    REQUIRE(!ok_js("efx.graphics.setRenderScale(0.5,{filter:'nearest'});"
                   "try{efx.graphics.setRenderScale(0);}catch(e){}"), "f5b js scale");
    float sc = 0;
    int f = -1;
    efx_render_render_scale(&sc, &f);
    if (!feq(sc, 0.5f) || f != EFX_FILTER_NEAREST)
        return fail("scale state after failed call");
    end_js();
    return 0;
}

/* F6a: resource root on the runtime + loadText/loadImage bindings */
static int resource_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) return fail("runtime");
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_RES_FIXTURES, &err);
    REQUIRE(res, "open fixtures");
    efx_runtime_set_resource(g_rt, res);
    int rc = efx_runtime_eval_string(g_rt, "test",
        "if (efx.io.loadText('hello.txt') !== 'hello efx\\n') throw new Error('text');"
        "var img = efx.graphics.loadImage('test_rgba.png');"
        "if (img.width !== 3 || img.height !== 2) throw new Error('dims');"
        "var px = efx.graphics.createTexture(img);"
        "if (px.width !== 3 || px.height !== 2) throw new Error('tex dims');"
        "var lt = efx.graphics.createTexture(efx.graphics.loadImage('test_rgba.png'));"
        "if (lt.width !== 3 || lt.height !== 2) throw new Error('composed tex dims');"
        "if (typeof efx.io.loadTexture !== 'undefined') throw new Error('loadTexture still present');"
        "img.destroy(); px.destroy(); lt.destroy();"
        "var e1 = 0; try { efx.io.loadText('nope.txt'); } catch (e) {"
        "  e1 = (e instanceof Error) ? 1 : 2; }"
        "if (e1 !== 1) throw new Error('missing not Error ('+e1+')');"
        "var e2 = 0; try { efx.io.loadText(5); } catch (e) {"
        "  e2 = (e instanceof TypeError) ? 1 : 2; }"
        "if (e2 !== 1) throw new Error('nonstring not TypeError ('+e2+')');");
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_resource_close(res);
    if (rc != 0) return fail("resource js snippet raised");
    return 0;
}

/* F14: audio namespace — load/play/handles/music/validation through the
   real binding + shared prelude sugar (headless core is device-free) */
static int audio_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) return fail("runtime");
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_AUDIO_FIXTURES, &err);
    REQUIRE(res, "open audio fixtures");
    efx_runtime_set_resource(g_rt, res);
    int rc = efx_runtime_eval_string(g_rt, "test",
        "var data = efx.audio.loadAudioData('tone.wav');"
        "if (!data || typeof data.destroy !== 'function') throw new Error('loadAudioData');"
        "var a = efx.audio.playAudio(data, { volume: 0.5, pan: -1 });"
        "if (!a) throw new Error('playAudio null');"
        "if (a.playing !== true) throw new Error('audio not playing');"
        "if (a.paused !== false) throw new Error('paused default');"
        "if (Math.abs(a.volume - 0.5) > 1e-6) throw new Error('volume getter');"
        "a.volume = 0.2; if (Math.abs(a.volume - 0.2) > 1e-6) throw new Error('volume setter');"
        "a.pan = 0.5; a.pitch = 1.5; a.loop = true;"
        "a.pause(); if (a.paused !== true || a.playing !== false) throw new Error('pause');"
        "a.resume(); if (a.paused !== false || a.playing !== true) throw new Error('resume');"
        "a.stop(); if (a.playing !== false) throw new Error('stop');"
        "a.destroy(); a.destroy();"
        "var stream = efx.audio.loadAudioStream('tone.mp3');"
        "if (!stream || typeof stream.destroy !== 'function') throw new Error('loadAudioStream');"
        "var b = efx.audio.playAudio(stream, { loop: true, volume: 0.3 });"
        "if (!b || b.playing !== true) throw new Error('stream play');"
        "b.pause(); b.resume(); b.stop(); b.destroy(); stream.destroy();"
        "if (typeof efx.audio.volume !== 'number') throw new Error('master getter');"
        "efx.audio.volume = 0.5; if (Math.abs(efx.audio.volume - 0.5) > 1e-6) throw new Error('master setter');"
        "var t1 = 0; try { efx.audio.loadAudioData(5); } catch (e) { t1 = (e instanceof TypeError) ? 1 : 2; }"
        "if (t1 !== 1) throw new Error('path type ('+t1+')');"
        "var t2 = 0; try { efx.audio.playAudio(data, { bogus: 1 }); } catch (e) { t2 = (e instanceof TypeError) ? 1 : 2; }"
        "if (t2 !== 1) throw new Error('unknown option ('+t2+')');"
        "var t3 = 0; try { efx.audio.loadAudioData('nope.wav'); } catch (e) { t3 = (e instanceof Error) ? 1 : 2; }"
        "if (t3 !== 1) throw new Error('missing audio ('+t3+')');"
        "var t4 = 0; try { efx.audio.playAudio({}); } catch (e) { t4 = (e instanceof TypeError) ? 1 : 2; }"
        "if (t4 !== 1) throw new Error('bad source ('+t4+')');"
        "data.destroy();"
        "var t5 = 0; try { efx.audio.playAudio(data); } catch (e) { t5 = (e instanceof Error) ? 1 : 2; }"
        "if (t5 !== 1) throw new Error('destroyed AudioData ('+t5+')');"
        "var t6 = 0; try { efx.audio.volume = -1; } catch (e) { t6 = (e instanceof RangeError) ? 1 : 2; }"
        "if (t6 !== 1) throw new Error('negative master ('+t6+')');");
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_resource_close(res);
    if (rc != 0) return fail("audio js snippet raised");
    return 0;
}

/* F6b/F6e: createTexture sampler + mipmap options reach the native create */
static int createTexture_js(void) {
    const char *code =
        "var img = efx.graphics.createImageData(1, 1,"
        "  new Uint8Array([1, 2, 3, 4]));"
        "efx.graphics.createTexture(img);"
        "efx.graphics.createTexture(img, { wrap: 'clamp', filter: 'nearest' });"
        "efx.graphics.createTexture(img, { wrap: 'mirror', filter: 'nearest' });"
        "efx.graphics.createTexture(img, { mipmaps: true });"
        "efx.graphics.createTexture(img, { mipmaps: false, filter: 'nearest' });"
        "function boom(fn) { try { fn(); } catch (e) {"
        "  return (e instanceof TypeError) ? 1 : 2; } return 0; }"
        "if (boom(function () { efx.graphics.createTexture(img, { wrap: 'bogus' }); }) !== 1)"
        "  throw new Error('bad wrap');"
        "if (boom(function () { efx.graphics.createTexture(img, { filter: 'bogus' }); }) !== 1)"
        "  throw new Error('bad filter');"
        "if (boom(function () { efx.graphics.createTexture(img, { nope: 1 }); }) !== 1)"
        "  throw new Error('unknown field');"
        "if (boom(function () { efx.graphics.createTexture(img, { mipmaps: 'yes' }); }) !== 1)"
        "  throw new Error('non-boolean mipmaps');";
    g_seq_n = 0;
    REQUIRE(!ok_js(code), "createTexture options snippet");
    int ok = g_seq_n == 5 &&
             g_seq_wrap[0] == EFX_TEX_WRAP_REPEAT &&
             g_seq_filter[0] == EFX_FILTER_LINEAR &&
             g_seq_mipmaps[0] == 0 &&
             g_seq_wrap[1] == EFX_TEX_WRAP_CLAMP &&
             g_seq_filter[1] == EFX_FILTER_NEAREST &&
             g_seq_wrap[2] == EFX_TEX_WRAP_MIRROR &&
             g_seq_filter[2] == EFX_FILTER_NEAREST &&
             g_seq_mipmaps[3] == 1 &&
             g_seq_filter[3] == EFX_FILTER_LINEAR &&
             g_seq_mipmaps[4] == 0 &&
             g_seq_filter[4] == EFX_FILTER_NEAREST;
    end_js();
    return ok ? 0 : fail("createTexture sampler/mipmap option mapping");
}

/* F8a: font data -> baked font -> measure/draw + option validation */
static int font_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) return fail("runtime");
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_RES_FIXTURES, &err);
    REQUIRE(res, "open fixtures");
    efx_runtime_set_resource(g_rt, res);
    int rc = efx_runtime_eval_string(g_rt, "test",
        "var fd = efx.graphics.loadFontData('font.ttf');"
        "var font = efx.graphics.createFont(fd, 32);"
        "if (font.size !== 32) throw new Error('size');"
        "if (!(font.lineHeight > 0)) throw new Error('lineHeight');"
        "if (!(font.ascent > 0)) throw new Error('ascent');"
        "if (!(font.descent < 0)) throw new Error('descent');"
        "var b = font.measure('hello world');"
        "if (!(b.width > 0) || b.lines !== 1) throw new Error('measure');"
        "var bw = font.measure('hello world', { width: 40 });"
        "if (bw.lines < 2) throw new Error('wrap lines');"
        "var bd = efx.graphics.drawText('AB', font, 10, 10, { color: [1, 0, 0, 1] });"
        "if (bd.lines !== 1) throw new Error('draw bounds');"
        "var fx = efx.graphics.createFont(fd, 24, { outline: { width: 2 },"
        "  shadow: { blur: 2, offset: [2, 2] } });"
        "efx.graphics.drawText('Hi', fx, 0, 0, { align: 'center',"
        "  outlineColor: [0, 0, 0, 1], shadowColor: [0, 0, 0, 1] });"
        "function boom(fn) { try { fn(); } catch (e) {"
        "  return e && e.constructor ? e.constructor.name : 'Error'; }"
        "  return 'none'; }"
        "if (boom(function () { efx.graphics.createFont(fd); }) !== 'TypeError')"
        "  throw new Error('missing size');"
        "if (boom(function () { efx.graphics.createFont(fd, 0); }) !== 'RangeError')"
        "  throw new Error('size 0');"
        "if (boom(function () { efx.graphics.createFont(fd, 16, { nope: 1 }); })"
        "    !== 'TypeError') throw new Error('unknown option');"
        "if (boom(function () { efx.graphics.createFont(fd, 16,"
        "    { outline: { width: 0 } }); }) !== 'RangeError')"
        "  throw new Error('outline width');"
        "if (boom(function () { efx.graphics.drawText('x', font, 0, 0,"
        "    { align: 'justify' }); }) !== 'TypeError')"
        "  throw new Error('justify without width');"
        "if (boom(function () { font.measure('x',"
        "    { align: 'bogus' }); }) !== 'TypeError')"
        "  throw new Error('bad align');"
        "if (boom(function () { efx.graphics.drawText('x', {}, 0, 0); }) !== 'TypeError')"
        "  throw new Error('non-font');"
        "font.destroy(); fx.destroy(); fd.destroy();"
        "if (boom(function () { font.size; }) !== 'TypeError')"
        "  throw new Error('destroyed getter');");
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_resource_close(res);
    if (rc != 0) return fail("font js snippet raised");
    return 0;
}

/* F6b: loadMeshData imports a fixture and wires createMesh */
static int gltf_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) return fail("runtime");
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_RES_FIXTURES "/gltf", &err);
    REQUIRE(res, "open gltf fixtures");
    efx_runtime_set_resource(g_rt, res);
    int rc = efx_runtime_eval_string(g_rt, "test",
        "var md = efx.graphics.loadMeshData('triangle.gltf');"
        "if (!(md instanceof Object) || md.surfaceCount !== 1) throw new Error('tri surfaceCount');"
        "var mesh = efx.graphics.createMesh(md);"
        "if (mesh.surfaceCount !== 1) throw new Error('mesh surfaceCount');"
        "mesh.destroy(); md.destroy();"
        "var q = efx.graphics.loadMeshData('quad.glb', { mesh: 'm' });"
        "if (q.surfaceCount !== 2) throw new Error('quad surfaceCount');"
        "q.destroy();"
        "var q2 = efx.graphics.loadMeshData('quad.glb', { mesh: 0 });"
        "if (q2.surfaceCount !== 2) throw new Error('quad index select');"
        "q2.destroy();"
        "function kind(fn) { try { fn(); } catch (e) {"
        "  if (e instanceof TypeError) return 'TypeError';"
        "  if (e instanceof Error) return 'Error';"
        "  return 'other'; } return 'none'; }"
        "if (kind(function () { efx.graphics.loadMeshData('corrupt.gltf'); }) !== 'Error')"
        "  throw new Error('corrupt not Error');"
        "if (kind(function () { efx.graphics.loadMeshData('triangle.gltf', { mesh: 'nope' }); }) !== 'Error')"
        "  throw new Error('unknown mesh not Error');"
        "if (kind(function () { efx.graphics.loadMeshData('triangle.gltf', { nope: 1 }); }) !== 'TypeError')"
        "  throw new Error('unknown field not TypeError');"
        "if (kind(function () { efx.graphics.loadMeshData('triangle.gltf', { mesh: {} }); }) !== 'TypeError')"
        "  throw new Error('bad mesh type not TypeError');"
        "if (kind(function () { efx.graphics.loadMeshData(5); }) !== 'TypeError')"
        "  throw new Error('bad path not TypeError');");
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_resource_close(res);
    if (rc != 0) return fail("gltf js snippet raised");
    return 0;
}

/* F6c/F15: skinned surface attributes accepted through createMeshData; the
 * script-built mesh has no rig payload but still exposes the query surface */
static int skin_js(void) {
    const char *code =
        "const P = [0,0,0, 1,0,0, 0,1,0];"
        "const J = [0,1,2,0, 1,0,0,0, 0,0,0,0];"
        "const W = [1,0,0,0, 0.5,0.5,0,0, 1,0,0,0];"
        "const md = efx.graphics.createMeshData([{ positions: P, joints: J, weights: W,"
        "  indices: [0,1,2] }]);"
        "if (md.surfaceCount !== 1) throw new Error('skinned surfaceCount');"
        "if (md.joints !== undefined || md.weights !== undefined)"
        "  throw new Error('rig must be opaque');"
        "if (md.clips !== undefined || md.jointCount !== undefined ||"
        "    md.clipCount !== undefined || md.skeleton !== undefined)"
        "  throw new Error('no rig query property');"
        "const mesh = efx.graphics.createMesh(md);"
        "if (mesh.clips !== undefined || mesh.skeleton !== undefined ||"
        "    mesh.jointCount !== 0 || mesh.jointNames.length !== 0)"
        "  throw new Error('script-built mesh rig queries');"
        "if (typeof mesh.pose !== 'function')"
        "  throw new Error('pose missing in F7');"
        "if (efx.playAnimation !== undefined || efx.pauseAnimation !== undefined ||"
        "    efx.blendAnimations !== undefined)"
        "  throw new Error('no playback helper');"
        "md.destroy(); mesh.destroy();"
        T_HELPER
        "t(() => efx.graphics.createMeshData([{ positions: P, joints: J }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, weights: W }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, joints: J, weights: [1,0,0,0] }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, joints: [0,1,2], weights: W }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, joints: ['a',0,0,0, 1,0,0,0, 0,0,0,0], weights: W }]), TypeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, joints: [0.5,0,0,0, 1,0,0,0, 0,0,0,0], weights: W }]), RangeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, joints: J, weights: ['x',0,0,0, 0,0,0,0, 0,0,0,0] }]), TypeError);"
        "t(() => efx.graphics.createMeshData([{ positions: P, joints: J, weights: W, bogus: 1 }]), TypeError);";
    REQUIRE(!ok_js(code), "skin js");
    end_js();
    return 0;
}

/* F7: poseMesh + the skinned draw option over an imported rig */
static int pose_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) return fail("runtime");
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_RES_FIXTURES "/gltf", &err);
    REQUIRE(res, "open gltf fixtures");
    efx_runtime_set_resource(g_rt, res);
    const char *code =
        "function kind(fn) { try { fn(); } catch (e) {"
        "  if (e instanceof TypeError) return 'TypeError';"
        "  if (e instanceof RangeError) return 'RangeError';"
        "  if (e instanceof Error) return 'Error'; return 'other'; } return 'none'; }"
        "var md = efx.graphics.loadMeshData('skin.gltf');"
        "var mesh = efx.graphics.createMesh(md); md.destroy();"
        "if (mesh.jointCount !== 2 || mesh.jointNames[0] !== 'Mid' ||"
        "    mesh.jointNames[1] !== 'Tip')"
        "  throw new Error('rig query names');"
        "mesh.pose( { clip: 'move', time: 0.25 });"
        "mesh.pose( { clip: 0, time: 0.5 });"
        "mesh.pose( [{ clip: 'move', time: 0.1, weight: 1 },"
        "                    { clip: 'turn', time: 0.6, weight: 2 }]);"
        "mesh.pose( { clip: 'move', time: 5.5 });"
        "if (kind(function () { mesh.pose( { clip: 'nope', time: 0 }); }) !== 'Error')"
        "  throw new Error('unknown clip name');"
        "if (kind(function () { mesh.pose( { clip: 9, time: 0 }); }) !== 'RangeError')"
        "  throw new Error('clip index range');"
        "if (kind(function () { mesh.pose( { clip: 'move', time: 0, weight: -1 }); }) !== 'RangeError')"
        "  throw new Error('negative weight');"
        "if (kind(function () { mesh.pose( { clip: 'move', time: 0, bogus: 1 }); }) !== 'TypeError')"
        "  throw new Error('unknown sample field');"
        "if (kind(function () { mesh.pose( { clip: 'move', time: 'x' }); }) !== 'TypeError')"
        "  throw new Error('time type');"
        "if (kind(function () { mesh.pose( { clip: {}, time: 0 }); }) !== 'TypeError')"
        "  throw new Error('clip type');"
        "if (kind(function () { mesh.pose( 5); }) !== 'TypeError')"
        "  throw new Error('pose type');"
        "efx.graphics.drawMesh(mesh, { skinned: true });"
        "efx.graphics.drawMesh(mesh);"
        "if (kind(function () { efx.graphics.drawMesh(mesh, { skinned: 1 }); }) !== 'TypeError')"
        "  throw new Error('skinned type');"
        "if (kind(function () { efx.graphics.drawMesh(mesh, { bogus: 1 }); }) !== 'TypeError')"
        "  throw new Error('draw unknown field');"
        "var plain = efx.graphics.createMesh(efx.graphics.createMeshData(["
        "  { positions: [0,0,0, 1,0,0, 0,1,0], indices: [0,1,2] }]));"
        "if (kind(function () { plain.pose( { clip: 0, time: 0 }); }) !== 'TypeError')"
        "  throw new Error('rig-less pose');"
        "if (kind(function () { efx.graphics.drawMesh(plain, { skinned: true }); }) !== 'TypeError')"
        "  throw new Error('rig-less skinned draw');"
        "plain.destroy(); mesh.destroy();";
    int rc = efx_runtime_eval_string(g_rt, "test", code);
    int n = 0;
    const efx_record *recs = efx_render_records(&n);
    int ok = rc == 0 && n >= 2 &&
             recs[n - 2].type == EFX_RECORD_MESH &&
             recs[n - 2].u.mesh.skinned == 1 &&
             recs[n - 1].type == EFX_RECORD_MESH &&
             recs[n - 1].u.mesh.skinned == 0;
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_resource_close(res);
    if (!ok) return fail("pose js");
    return 0;
}

/* F15: document/library API + Godot addressing + joint queries */
static int f15_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) return fail("runtime");
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_RES_FIXTURES "/gltf", &err);
    REQUIRE(res, "open gltf fixtures");
    efx_runtime_set_resource(g_rt, res);
    const char *code =
        "function kind(fn) { try { fn(); } catch (e) {"
        "  if (e instanceof TypeError) return 'TypeError';"
        "  if (e instanceof RangeError) return 'RangeError';"
        "  if (e instanceof Error) return 'Error'; return 'other'; } return 'none'; }"
        "var doc = efx.graphics.loadGltf('skin.gltf');"
        "if (doc.meshNames.join(',') !== 'm') throw new Error('meshNames');"
        "if (doc.animationNames.join(',') !== 'move,turn,clip2')"
        "  throw new Error('animationNames');"
        "var md = doc.createMeshData({ mesh: 'm' });"
        "var lib = doc.createAnimationLibrary();"
        "if (lib.clipNames.join(',') !== 'move,turn,clip2')"
        "  throw new Error('clipNames');"
        "var mesh = efx.graphics.createMesh(md); md.destroy();"
        "mesh.setAnimationLibrary(lib, 'loco'); lib.destroy();"
        "if (mesh.animationLibraryNames.length !== 2 ||"
        "    mesh.animationLibraryNames[0] !== '' ||"
        "    mesh.animationLibraryNames[1] !== 'loco')"
        "  throw new Error('library names');"
        "mesh.pose({ clip: 'loco/move', time: 0.25 });"
        "var jm = mesh.jointMatrix('Mid');"
        "var sm = mesh.skinMatrix(0);"
        "if (jm.length !== 16 || sm.length !== 16) throw new Error('matrix shape');"
        "if (kind(function () { mesh.jointMatrix('nope'); }) !== 'Error')"
        "  throw new Error('unknown joint');"
        "if (kind(function () { mesh.jointMatrix(9); }) !== 'RangeError')"
        "  throw new Error('joint range');"
        "if (kind(function () { mesh.jointMatrix({}); }) !== 'TypeError')"
        "  throw new Error('joint type');"
        "if (kind(function () { mesh.setAnimationLibrary(lib); }) !== 'TypeError')"
        "  throw new Error('destroyed library');"
        "if (kind(function () { mesh.setAnimationLibrary(doc); }) !== 'TypeError')"
        "  throw new Error('wrong library type');"
        "var lib2 = efx.graphics.loadAnimationLibrary('skin.gltf');"
        "if (kind(function () { mesh.setAnimationLibrary(lib2, 'a/b'); }) !== 'TypeError')"
        "  throw new Error('slash slot');"
        "mesh.setAnimationLibrary(lib2);"
        "if (mesh.animationLibraryNames.indexOf('') < 0) throw new Error('default slot');"
        "mesh.pose({ clip: 'move', time: 0.1 });"
        "if (kind(function () { mesh.pose({ clip: 'loco/nope', time: 0 }); }) !== 'Error')"
        "  throw new Error('unknown named clip');"
        "doc.destroy();"
        "if (kind(function () { doc.meshNames; }) !== 'TypeError')"
        "  throw new Error('destroyed document');"
        "var plain = efx.graphics.createMesh(efx.graphics.createMeshData(["
        "  { positions: [0,0,0, 1,0,0, 0,1,0], indices: [0,1,2] }]));"
        "if (kind(function () { plain.setAnimationLibrary(lib2); }) !== 'TypeError')"
        "  throw new Error('static library');"
        "plain.destroy(); mesh.destroy(); lib2.destroy();";
    int rc = efx_runtime_eval_string(g_rt, "test", code);
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_resource_close(res);
    if (rc != 0) return fail("f15 js");
    return 0;
}

/* F6d: evaluate REPL lines in the persistent global context — a throwing
 * line is recovered (fatal error flag stays clear), state persists across
 * lines, and efx.quit is a requested shutdown, not an error */
static int repl_eval(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    efx_runtime *rt = efx_runtime_new(NULL, 0);
    if (!rt) {
        return fail("runtime");
    }
    int ok = 1;
    if (efx_runtime_eval_repl_line(rt, "let x = 2") != 0) ok = 0;
    if (efx_runtime_eval_repl_line(rt, "if (x + 3 !== 5) throw new Error('state lost')") != 0) ok = 0;
    if (efx_runtime_eval_repl_line(rt, "throw new Error('repl-boom')") != 1) ok = 0;
    if (efx_runtime_in_error(rt)) ok = 0;
    if (efx_runtime_eval_repl_line(rt, "x + 1") != 0) ok = 0;
    if (efx_runtime_in_error(rt)) ok = 0;
    if (efx_runtime_eval_repl_line(rt, "efx.quit(7)") != 0) ok = 0;
    if (!efx_runtime_quit_requested(rt)) ok = 0;
    if (efx_runtime_quit_code(rt) != 7) ok = 0;
    if (efx_runtime_in_error(rt)) ok = 0;
    efx_runtime_destroy(rt);
    efx_render_end_frame();
    efx_render_shutdown();
    return ok ? 0 : fail("repl line evaluation");
}

/* F13: gamepad namespace bindings through the real quickjs runtime:
 * count/get/pad-view queries, connect/disconnect callbacks with the pad view,
 * validation/unsubscribe matrix (driven by the C injection seam). */
static int gamepad_js(void) {
    efx_input_reset();
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) {
        return fail("runtime");
    }
    int rc = 0;
    const char *setup =
        "globalThis.__log = [];"
        "function kind(fn){ try { fn(); return 'none'; } catch (e) { return e.constructor.name; } }"
        "if (efx.gamepad.count !== 0) throw new Error('initial count');"
        "if (efx.gamepad.get(0) !== null) throw new Error('initial get');"
        "if (kind(() => efx.gamepad.onConnect(5)) !== 'TypeError') throw new Error('non-function reg');"
        "if (kind(() => efx.gamepad.onDisconnect(null)) !== 'TypeError') throw new Error('non-function reg2');"
        "var off = efx.gamepad.onConnect(function () { __log.push('SHOULD-NOT-FIRE'); });"
        "off(); off();"
        "efx.gamepad.onConnect(function (p) { __log.push('connect:' + p.name + ':' + p.connected); });"
        "efx.gamepad.onDisconnect(function (p) { __log.push('disconnect:' + p.name); });"
        "efx.registerUpdateHook(function (dt) {"
        "  var p = efx.gamepad.get(0);"
        "  __log.push('u:' + efx.gamepad.count + ':' + (p ? p.axis('leftX') : 'null') + ':' +"
        "    (p ? p.isDown('south') : 'null')); });";
    if (efx_runtime_eval_string(g_rt, "gp-setup", setup) != 0) {
        rc = fail("gamepad setup");
        goto done;
    }

    unsigned char btns[1] = {1};
    float axes[6] = {0.25f, -0.5f, 0.0f, 0.0f, 0.0f, 0.0f};
    efx_input_gamepad_inject_connect(0, "Pad", NULL, 1);
    efx_input_gamepad_inject_state(0, 1, btns, 6, axes);
    efx_input_begin_frame();
    if (efx_runtime_dispatch_input(g_rt) != EFX_HOOK_OK) {
        rc = fail("gamepad dispatch");
        goto done;
    }
    if (efx_runtime_eval_string(g_rt, "gp-mid",
        "if (efx.gamepad.count !== 1) throw new Error('count');"
        "var p = efx.gamepad.get(0);"
        "if (!p || !p.connected || p.name !== 'Pad' || !p.mapped) throw new Error('view');"
        "if (!p.isDown('south') || !p.isPressed('south') || p.isReleased('south')) throw new Error('button');"
        "if (p.axis('leftX') !== 0.25) throw new Error('axis');"
        "if (p.rawButton(0) !== 1) throw new Error('rawButton');"
        "if (p.rawAxis(0) !== 0.25) throw new Error('rawAxis');"
        "if (kind(() => p.isDown('notabutton')) !== 'TypeError') throw new Error('unknown button');"
        "if (kind(() => p.axis('leftZ')) !== 'TypeError') throw new Error('unknown axis');"
        "if (kind(() => p.rawButton('x')) !== 'TypeError') throw new Error('bad raw index');"
        "if (__log.join('|') !== 'connect:Pad:true') throw new Error('connect log: ' + __log.join('|'));"
        "if (efx.gamepad.get(3) !== null) throw new Error('empty slot');") != 0) {
        rc = fail("gamepad mid-frame state");
        goto done;
    }
    if (efx_runtime_call_hook(g_rt, 1, 0.0) != EFX_HOOK_OK) {
        rc = fail("gamepad update hook");
        goto done;
    }
    if (efx_runtime_eval_string(g_rt, "gp-frame1",
        "if (__log.join('|') !== 'connect:Pad:true|u:1:0.25:true')"
        "  throw new Error('callback-before-update: ' + __log.join('|'));") != 0) {
        rc = fail("gamepad callback ordering");
        goto done;
    }
    efx_input_end_frame();

    efx_input_gamepad_inject_disconnect(0);
    efx_input_begin_frame();
    if (efx_runtime_dispatch_input(g_rt) != EFX_HOOK_OK) {
        rc = fail("gamepad disconnect dispatch");
        goto done;
    }
    if (efx_runtime_eval_string(g_rt, "gp-frame2",
        "if (efx.gamepad.count !== 0 || efx.gamepad.get(0) !== null)"
        "  throw new Error('disconnect state');"
        "if (__log[__log.length - 1] !== 'disconnect:Pad')"
        "  throw new Error('disconnect log: ' + __log.join('|'));") != 0) {
        rc = fail("gamepad disconnect");
        goto done;
    }
    efx_input_end_frame();

done:
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    return rc;
}

/* F9: input namespace bindings + frame-staged dispatch through the real
 * quickjs runtime: query/event parity, validation/unsubscribe matrix, and
 * callback-before-update ordering (injected via the C simulation seam). */
static int input_js(void) {
    efx_input_reset();
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    efx_input_set_window(1024, 600, 1.0f);
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) {
        return fail("runtime");
    }
    int rc = 0;
    const char *setup =
        "globalThis.__log = [];"
        "function kind(fn){ try { fn(); return 'none'; } catch (e) { return e.constructor.name; } }"
        "if (kind(() => efx.keyboard.isDown('notakey')) !== 'TypeError') throw new Error('unknown key');"
        "if (kind(() => efx.mouse.isDown('side')) !== 'TypeError') throw new Error('unknown button');"
        "if (kind(() => efx.keyboard.onDown(5)) !== 'TypeError') throw new Error('non-function reg');"
        "if (kind(() => efx.mouse.onWheel(null)) !== 'TypeError') throw new Error('non-function reg2');"
        "var off = efx.keyboard.onDown(function () { __log.push('SHOULD-NOT-FIRE'); });"
        "off(); off();"
        "efx.keyboard.onDown(function (e) { __log.push('kd:' + e.key + ':' + e.repeat + ':' + e.mods.join(',')); });"
        "efx.keyboard.onUp(function (e) { __log.push('ku:' + e.key); });"
        "efx.keyboard.onChar(function (e) { __log.push('ch:' + e.char); });"
        "efx.mouse.onMove(function (e) { __log.push('mm:' + e.x + ':' + e.dx); });"
        "efx.mouse.onWheel(function (e) { __log.push('mw:' + e.dx + ':' + e.dy); });"
        "efx.registerUpdateHook(function (dt) {"
        "  __log.push('u:' + efx.keyboard.isDown('space') + ':' +"
        "    efx.keyboard.isPressed('space') + ':' + efx.keyboard.isReleased('space')); });";
    if (efx_runtime_eval_string(g_rt, "input-setup", setup) != 0) {
        rc = fail("input setup");
        goto done;
    }
    int key = efx_input_key_id("space");
    efx_input_inject_key(key, 1, 0, EFX_INPUT_MOD_SHIFT);
    efx_input_inject_char('A');
    efx_input_inject_mouse_move(10, 20, 3, 4);
    efx_input_inject_wheel(0, 2);
    efx_input_begin_frame();
    if (efx_runtime_dispatch_input(g_rt) != EFX_HOOK_OK) {
        rc = fail("input dispatch");
        goto done;
    }
    if (efx_runtime_eval_string(g_rt, "input-mid",
        "if (__log.join('|') !== 'kd:space:false:shift|ch:A|mm:10:3|mw:0:2')"
        "  throw new Error('order/params: ' + __log.join('|'));"
        "if (!efx.keyboard.isDown('space') || !efx.keyboard.isPressed('space') ||"
        "    efx.keyboard.isReleased('space')) throw new Error('key state');"
        "if (efx.mouse.x !== 10 || efx.mouse.y !== 20) throw new Error('pointer');"
        "if (efx.mouse.delta[0] !== 3 || efx.mouse.delta[1] !== 4) throw new Error('delta');"
        "if (efx.mouse.wheel[0] !== 0 || efx.mouse.wheel[1] !== 2) throw new Error('wheel');"
        "if (efx.window.width !== 1024 || efx.window.height !== 600 || efx.window.dpiScale !== 1)"
        "  throw new Error('window');"
        "if (efx.window.size[0] !== 1024 || efx.window.size[1] !== 600) throw new Error('window size');") != 0) {
        rc = fail("input mid-frame state");
        goto done;
    }
    if (efx_runtime_call_hook(g_rt, 1, 0.0) != EFX_HOOK_OK) {
        rc = fail("input update hook");
        goto done;
    }
    if (efx_runtime_eval_string(g_rt, "input-frame1",
        "if (__log.join('|') !== 'kd:space:false:shift|ch:A|mm:10:3|mw:0:2|u:true:true:false')"
        "  throw new Error('callback-before-update: ' + __log.join('|'));") != 0) {
        rc = fail("callback ordering");
        goto done;
    }
    efx_input_end_frame();

    efx_input_begin_frame();
    if (efx_runtime_call_hook(g_rt, 1, 0.0) != EFX_HOOK_OK) {
        rc = fail("frame2 update");
        goto done;
    }
    if (efx_runtime_eval_string(g_rt, "input-frame2",
        "if (__log[__log.length - 1] !== 'u:true:false:false') throw new Error('edge expiry');") != 0) {
        rc = fail("press edge expiry");
        goto done;
    }
    efx_input_end_frame();

    efx_input_inject_key(key, 0, 0, 0);
    efx_input_begin_frame();
    if (efx_runtime_dispatch_input(g_rt) != EFX_HOOK_OK ||
        efx_runtime_call_hook(g_rt, 1, 0.0) != EFX_HOOK_OK) {
        rc = fail("release dispatch");
        goto done;
    }
    if (efx_runtime_eval_string(g_rt, "input-frame3",
        "if (__log[__log.length - 2] !== 'ku:space' ||"
        "    __log[__log.length - 1] !== 'u:false:false:true')"
        "  throw new Error('release: ' + __log.join('|'));") != 0) {
        rc = fail("release edge");
        goto done;
    }
    efx_input_end_frame();

    efx_input_begin_frame();
    if (efx_runtime_call_hook(g_rt, 1, 0.0) != EFX_HOOK_OK) {
        rc = fail("frame4 update");
        goto done;
    }
    if (efx_runtime_eval_string(g_rt, "input-frame4",
        "if (__log[__log.length - 1] !== 'u:false:false:false') throw new Error('release expiry');") != 0) {
        rc = fail("release edge expiry");
        goto done;
    }
    efx_input_end_frame();

    efx_input_inject_key(efx_input_key_id("a"), 1, 0, 0);
    efx_input_focus_lost();
    efx_input_begin_frame();
    if (efx_runtime_eval_string(g_rt, "input-focus",
        "if (efx.keyboard.isDown('a')) throw new Error('focus clearing');") != 0) {
        rc = fail("focus clearing");
        goto done;
    }
    efx_input_end_frame();

done:
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    return rc;
}

/* F10: run an entry in a fresh runtime bound to `root`; returns 1 when the
 * run raised/reported an error (the expected outcome for the error cases). */
static int module_expect_error(const char *root, const char *entry,
                               const char *source) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    efx_runtime *rt = efx_runtime_new(NULL, 0);
    if (!rt) {
        efx_render_end_frame();
        efx_render_shutdown();
        return 0;
    }
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(root, &err);
    if (!res) {
        efx_runtime_destroy(rt);
        efx_render_end_frame();
        efx_render_shutdown();
        return 0;
    }
    efx_runtime_set_resource(rt, res);
    int rc = efx_runtime_run_entry(rt, entry, source);
    int failed = (rc != 0) || efx_runtime_in_error(rt);
    efx_runtime_destroy(rt);
    efx_resource_close(res);
    efx_render_end_frame();
    efx_render_shutdown();
    return failed;
}

/* F10: the shared CommonJS runtime driven through the desktop binding —
 * relative/parent/root resolution, the .js fallback, cache identity, cycles,
 * __esModule interop, star re-export, JSON modules, and module errors. */
static int module_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) {
        efx_render_end_frame();
        efx_render_shutdown();
        return fail("runtime");
    }
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_MOD_FIXTURES, &err);
    REQUIRE(res, "open module fixtures");
    efx_runtime_set_resource(g_rt, res);
    const char *entry =
        "var m1 = require('./lib/math.js');"
        "var m2 = require('./lib/math.js');"
        "globalThis.__m = {"
        "  ident: m1 === m2, sum: m1.add(1, 2), value: m1.value,"
        "  root: require('shared/util.js').tag,"
        "  parent: require('./lib/uses_parent.js').tag,"
        "  fallback: require('./lib/math').value,"
        "  jsonName: require('./json/config.json').name,"
        "  cycName: require('./cycle/a.js').name,"
        "  cycB: require('./cycle/a.js').b.name,"
        "  cycAName: require('./cycle/a.js').b.aName,"
        "  cycDone: require('./cycle/a.js').done,"
        "  interop: require('./interop/consumer.js').got,"
        "  starNamed: require('./interop/star.js').named,"
        "  starExtra: require('./interop/star.js').extra"
        "};";
    int rc = efx_runtime_run_entry(g_rt, "entry.js", entry);
    if (rc != 0 || efx_runtime_in_error(g_rt)) {
        end_js();
        efx_resource_close(res);
        return fail("module success entry raised");
    }
    rc = efx_runtime_eval_string(g_rt, "check",
        "var m = globalThis.__m;"
        "if (!m.ident || m.sum !== 3 || m.value !== 21) throw new Error('identity/math');"
        "if (m.root !== 'shared' || m.parent !== 'shared') throw new Error('resolution');"
        "if (m.fallback !== 21) throw new Error('fallback');"
        "if (m.jsonName !== 'config') throw new Error('json');"
        "if (m.cycName !== 'a' || m.cycB !== 'b' || m.cycAName !== 'a' || !m.cycDone)"
        "  throw new Error('cycle');"
        "if (m.interop !== 42) throw new Error('interop');"
        "if (m.starNamed !== 'hello' || m.starExtra !== 'x') throw new Error('star');");
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_resource_close(res);
    if (rc != 0) {
        return fail("module semantics assertion failed");
    }

    if (!module_expect_error(EFX_MOD_FIXTURES, "entry.js",
                             "require('./definitely_missing.js');")) {
        return fail("missing module did not error");
    }
    if (!module_expect_error(EFX_MOD_FIXTURES, "entry.js",
                             "require('../outside.js');")) {
        return fail("root escape did not error");
    }
    if (!module_expect_error(EFX_MOD_FIXTURES, "entry.js",
                             "require('./json/bad.json');")) {
        return fail("invalid JSON did not error");
    }
    if (!module_expect_error(EFX_MOD_FIXTURES, "entry.js",
                             "import x from './lib/math.js';")) {
        return fail("static import did not error");
    }
    if (!module_expect_error(EFX_MOD_FIXTURES, "not_a_module.js", NULL)) {
        return fail("missing entry did not error");
    }
    if (!module_expect_error(EFX_MOD_ERROR_FIXTURES, "main.js", NULL)) {
        return fail("throwing module did not error");
    }
    return 0;
}

/* F10: module-shaped and global entry hooks register once, in order, with
 * the same pick_hooks semantics on the desktop binding. */
static int module_hooks_js(void) {
    const char *root = EFX_MOD_FIXTURES;
    int ok = 1;

    /* exported hooks == local declarations: the explicit hook stays first and
       the entry hook is registered once (not twice) */
    {
        efx_render_install_sink(&g_sink);
        efx_render_reset_state();
        efx_render_set_viewport(1024, 600);
        efx_render_begin_frame();
        int err = EFX_RESOURCE_OK;
        efx_resource *res = efx_resource_open(root, &err);
        g_rt = efx_runtime_new(NULL, 0);
        if (!g_rt || !res) {
            ok = 0;
        } else {
            efx_runtime_set_resource(g_rt, res);
            const char *entry =
                "globalThis.__calls = [];"
                "function update(dt) { globalThis.__calls.push('u' + dt); }"
                "function render() { globalThis.__calls.push('r'); }"
                "module.exports.update = update;"
                "module.exports.render = render;"
                "efx.registerUpdateHook(function () { globalThis.__calls.push('explicit'); });";
            if (efx_runtime_run_entry(g_rt, "hooks.js", entry) != 0 ||
                efx_runtime_in_error(g_rt)) {
                ok = 0;
            } else {
                int has_u = 0, has_r = 0;
                efx_runtime_pick_hooks(g_rt, &has_u, &has_r);
                if (!has_u || !has_r) {
                    ok = 0;
                } else if (efx_runtime_call_hook(g_rt, 1, 0.5) != EFX_HOOK_OK ||
                           efx_runtime_call_hook(g_rt, 0, 0.0) != EFX_HOOK_OK) {
                    ok = 0;
                } else if (efx_runtime_eval_string(g_rt, "check",
                        "if (globalThis.__calls.join(',') !== 'explicit,u0.5,r')"
                        "  throw new Error(globalThis.__calls.join(','));") != 0) {
                    ok = 0;
                }
            }
        }
        efx_runtime_destroy(g_rt);
        g_rt = NULL;
        efx_render_end_frame();
        efx_render_shutdown();
        efx_resource_close(res);
        if (!ok) return fail("module-shaped exported hooks");
    }

    /* exports-only entry (no local declarations) */
    {
        efx_render_install_sink(&g_sink);
        efx_render_reset_state();
        efx_render_set_viewport(1024, 600);
        efx_render_begin_frame();
        int err = EFX_RESOURCE_OK;
        efx_resource *res = efx_resource_open(root, &err);
        g_rt = efx_runtime_new(NULL, 0);
        if (!g_rt || !res) {
            ok = 0;
        } else {
            efx_runtime_set_resource(g_rt, res);
            const char *entry =
                "globalThis.__n = 0;"
                "module.exports.update = function () { globalThis.__n++; };"
                "module.exports.render = function () {};";
            int has_u = 0, has_r = 0;
            if (efx_runtime_run_entry(g_rt, "hooks2.js", entry) != 0 ||
                efx_runtime_in_error(g_rt)) {
                ok = 0;
            } else {
                efx_runtime_pick_hooks(g_rt, &has_u, &has_r);
                if (!has_u || !has_r ||
                    efx_runtime_call_hook(g_rt, 1, 0.0) != EFX_HOOK_OK ||
                    efx_runtime_eval_string(g_rt, "check",
                        "if (globalThis.__n !== 1) throw new Error('exports hook');") != 0) {
                    ok = 0;
                }
            }
        }
        efx_runtime_destroy(g_rt);
        g_rt = NULL;
        efx_render_end_frame();
        efx_render_shutdown();
        efx_resource_close(res);
        if (!ok) return fail("exports-only hooks");
    }

    /* global-only entry still works through the load-time sugar */
    {
        efx_render_install_sink(&g_sink);
        efx_render_reset_state();
        efx_render_set_viewport(1024, 600);
        efx_render_begin_frame();
        int err = EFX_RESOURCE_OK;
        efx_resource *res = efx_resource_open(root, &err);
        g_rt = efx_runtime_new(NULL, 0);
        if (!g_rt || !res) {
            ok = 0;
        } else {
            efx_runtime_set_resource(g_rt, res);
            const char *entry =
                "globalThis.__g = 0;"
                "function update() { globalThis.__g++; }"
                "function render() {}";
            int has_u = 0, has_r = 0;
            if (efx_runtime_run_entry(g_rt, "hooks3.js", entry) != 0 ||
                efx_runtime_in_error(g_rt)) {
                ok = 0;
            } else {
                efx_runtime_pick_hooks(g_rt, &has_u, &has_r);
                if (!has_u || !has_r ||
                    efx_runtime_call_hook(g_rt, 1, 0.0) != EFX_HOOK_OK ||
                    efx_runtime_eval_string(g_rt, "check",
                        "if (globalThis.__g !== 1) throw new Error('global hook');") != 0) {
                    ok = 0;
                }
            }
        }
        efx_runtime_destroy(g_rt);
        g_rt = NULL;
        efx_render_end_frame();
        efx_render_shutdown();
        efx_resource_close(res);
        if (!ok) return fail("global-sugar hooks");
    }
    return 0;
}

/* F11: drawBillboard records a world-space quad with the 3D camera */
static int billboard_js(void) {
    const char *code =
        "const t = efx.graphics.createTexture(efx.graphics.createImageData(4, 4,"
        "  new Uint8Array(4 * 4 * 4).fill(255)));"
        "efx.graphics.setCamera3D([0, 0, 5], [0, 0, 0], 60);"
        "efx.graphics.setBlendMode('additive');"
        "efx.graphics.drawBillboard(t, [1, 2, 3], { size: [2, 3], facing: 'y',"
        "  rotation: 45, color: [0.5, 0.25, 0.1, 0.8] });"
        "try { efx.graphics.drawBillboard(undefined, [0,0,0], { size: [1,1] }); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }"
        "efx.graphics.drawBillboard(t, [0,0,0], { size: [0,1] });";
    REQUIRE(!ok_js(code), "billboard js snippet");
    REQUIRE(rec_count() == 1, "billboard record count");
    int n = 0;
    const efx_record *r = efx_render_records(&n);
    REQUIRE(r[0].type == EFX_RECORD_BILLBOARD, "billboard record type");
    const efx_billboard_record *b = &r[0].u.billboard;
    REQUIRE(feq(b->pos[0], 1) && feq(b->pos[2], 3) && feq(b->w, 2) &&
            b->facing == EFX_FACING_Y && b->blend == EFX_BLEND_ADDITIVE &&
            feq(b->camera.pos[2], 5), "billboard record fields");
    end_js();
    return 0;
}

/* F11: createParticleSystem config, emit/count/speedScale/destroy lifecycle */
static int particles_js(void) {
    const char *code =
        "const t = efx.graphics.createTexture(efx.graphics.createImageData(4, 4,"
        "  new Uint8Array(4 * 4 * 4).fill(255)));"
        "const ps = efx.graphics.createParticleSystem(t, 32,"
        "  [1, 2], { emissionRate: 10, position: [0, 0, 0],"
        "  direction: [0, 1, 0], speed: [1, 2], gravity: [0, -1, 0],"
        "  sizes: [1, 3], colors: [[1, 0, 0, 1], [1, 1, 0, 0]],"
        "  facing: 'view', blend: 'additive', emissionShape: { shape: 'sphere', size: [1, 1, 1] } });"
        "if (ps.count !== 0) throw new Error('fresh count ' + ps.count);"
        "ps.emit(5);"
        "if (ps.count !== 5) throw new Error('emit count ' + ps.count);"
        "ps.speedScale = 2;"
        "if (ps.speedScale !== 2) throw new Error('speedScale');"
        "efx.graphics.drawParticles(ps);"
        "ps.set({ emissionRate: 0, position: [1, 0, 0] });"
        "ps.pause(); ps.start(); ps.reset();"
        "if (ps.count !== 0) throw new Error('reset');"
        "ps.destroy();"
        "try { ps.emit(1); throw new Error('no'); } catch (e) {"
        "  if (!(e instanceof TypeError)) throw e; }"
        "try { efx.graphics.createParticleSystem(undefined, 4, 1); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }"
        "try { efx.graphics.createParticleSystem(t, 0, 1); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof RangeError)) throw e; }";
    REQUIRE(!ok_js(code), "particles js snippet");
    REQUIRE(rec_count() == 1, "particle record count");
    int n = 0;
    const efx_record *r = efx_render_records(&n);
    REQUIRE(r[0].type == EFX_RECORD_PARTICLES, "particle record type");
    end_js();
    return 0;
}

/* F11: drawSprites is a 2D batch and records nothing when an entry is bad.
 * Single runtime: the harness registers resource classes once per process. */
static int sprites_js(void) {
    const char *code =
        "const t = efx.graphics.createTexture(efx.graphics.createImageData(4, 4,"
        "  new Uint8Array(4 * 4 * 4).fill(255)));"
        "efx.graphics.drawSprites(t, [{ x: 0, y: 0, size: [4, 4] }, { x: 10, y: 0, rotation: 45 }]);"
        "try { efx.graphics.drawSprites(t, [{ x: 0, y: 0 }, { x: 1, y: 1, size: [0, 5] }]);"
        "  throw new Error('no'); } catch (e) {"
        "  if (!(e instanceof RangeError)) throw e; }";
    REQUIRE(!ok_js(code), "sprites js snippet");
    /* two valid sprites recorded; the failed call recorded none */
    REQUIRE(rec_count() == 2, "drawSprites atomicity / count");
    end_js();
    return 0;
}

static int texture_region_js(void) {
    const char *code =
        T_HELPER
        "var img = efx.graphics.createImageData(4, 4, new Uint8Array(4 * 4 * 4));"
        "var patch = efx.graphics.createImageData(2, 2, new Uint8Array(2 * 2 * 4).fill(9));"
        "var atlas = efx.graphics.createImageData(4, 4, new Uint8Array(4 * 4 * 4).fill(7));"
        "var dyn = efx.graphics.createTexture(img, { dynamic: true });"
        "var plain = efx.graphics.createTexture(img);"
        "dyn.update(patch, 1, 2);"
        "dyn.update(atlas, 0, 0, { sourceRect: { x: 1, y: 1, w: 2, h: 2 } });"
        "dyn.update(patch, 2, 2);"
        "t(function () { dyn.update(patch, 1); }, TypeError);"
        "t(function () { dyn.update(patch, '1', 0); }, TypeError);"
        "t(function () { dyn.update(patch, NaN, 0); }, TypeError);"
        "t(function () { dyn.update(patch, 1.5, 0); }, RangeError);"
        "t(function () { dyn.update(patch, 0, 0, 5); }, TypeError);"
        "t(function () { dyn.update(patch, 0, 0, { x: 1 }); }, TypeError);"
        "t(function () { dyn.update(patch, 0, 0, { sourceRect: 5 }); }, TypeError);"
        "t(function () { dyn.update(patch, 0, 0, { sourceRect: { x: 0, y: 0, w: '1', h: 1 } }); }, TypeError);"
        "t(function () { dyn.update(patch, 0, 0, { sourceRect: { x: 0.5, y: 0, w: 1, h: 1 } }); }, RangeError);"
        "t(function () { dyn.update(patch, 0, 0, { sourceRect: { x: 0, y: 0, w: 0, h: 1 } }); }, RangeError);"
        "t(function () { dyn.update(patch, 0, 0, { sourceRect: { x: 1, y: 0, w: 2, h: 1 } }); }, RangeError);"
        "t(function () { dyn.update(patch, 3, 0); }, RangeError);"
        "t(function () { dyn.update(patch, -1, 0); }, RangeError);"
        "t(function () { plain.update(patch, 0, 0); }, TypeError);"
        "var idx = efx.graphics.createImageData(2, 2, new Uint8Array(4), { format: 'indexed8' });"
        "t(function () { dyn.update(idx, 0, 0); }, TypeError);"
        "dyn.destroy();"
        "t(function () { dyn.update(patch, 0, 0); }, TypeError);";
    REQUIRE(!ok_js(code), "texture region js snippet");
    REQUIRE(g_update_n == 3, "valid region updates reached sink");
    REQUIRE(g_update_regions[0].x == 1 && g_update_regions[0].y == 2 &&
                g_update_regions[0].src_x == 0 && g_update_regions[0].src_y == 0 &&
                g_update_regions[0].w == 2 && g_update_regions[0].h == 2 &&
                g_update_regions[0].src_w == 2 && g_update_regions[0].src_h == 2,
            "first region descriptor");
    REQUIRE(g_update_regions[1].x == 0 && g_update_regions[1].y == 0 &&
                g_update_regions[1].src_x == 1 && g_update_regions[1].src_y == 1 &&
                g_update_regions[1].w == 2 && g_update_regions[1].h == 2 &&
                g_update_regions[1].src_w == 4 && g_update_regions[1].src_h == 4,
            "sourceRect region descriptor");
    REQUIRE(g_update_regions[2].x == 2 && g_update_regions[2].y == 2 &&
                g_update_regions[2].w == 2 && g_update_regions[2].h == 2,
            "overlap call order descriptor");
    REQUIRE(g_update_formats[0] == EFX_TEX_FORMAT_RGBA8,
            "region format forwarding");
    end_js();
    return 0;
}

static int indexed_image_js(void) {
    const char *code =
        "function kind(fn) { try { fn(); } catch (e) {"
        "  if (e instanceof TypeError) return 'TypeError';"
        "  if (e instanceof RangeError) return 'RangeError';"
        "  return 'Error'; } return 'none'; }"
        "var img = efx.graphics.createImageData(2, 2,"
        "  new Uint8Array([0, 1, 2, 3]), { format: 'indexed8' });"
        "if (img.width !== 2 || img.height !== 2) throw new Error('dims');"
        "var tex = efx.graphics.createTexture(img);"
        "if (tex.width !== 2 || tex.height !== 2) throw new Error('tex dims');"
        "if (kind(function () {"
        "  efx.graphics.createTexture(img, { filter: 'linear' });"
        "}) !== 'TypeError') throw new Error('linear indexed accepted');"
        "if (kind(function () {"
        "  efx.graphics.createTexture(img, { mipmaps: true });"
        "}) !== 'TypeError') throw new Error('mipmapped indexed accepted');"
        "var dyn = efx.graphics.createTexture(img, { dynamic: true });"
        "dyn.update(efx.graphics.createImageData(2, 2,"
        "  new Uint8Array([3, 2, 1, 0]), { format: 'indexed8' }));"
        "if (kind(function () {"
        "  dyn.update(efx.graphics.createImageData(2, 2, new Uint8Array(16)));"
        "}) !== 'TypeError') throw new Error('rgba8 update accepted');"
        "if (kind(function () {"
        "  efx.graphics.createImageData(2, 2, new Uint8Array(3),"
        "    { format: 'indexed8' });"
        "}) !== 'RangeError') throw new Error('indexed length');"
        "if (kind(function () {"
        "  efx.graphics.createImageData(2, 2, new Uint8Array(16),"
        "    { format: 'rgb565' });"
        "}) !== 'RangeError') throw new Error('bad format');"
        "dyn.destroy(); tex.destroy(); img.destroy();";
    g_seq_n = 0;
    REQUIRE(!ok_js(code), "indexed image js");
    int ok = g_seq_n == 2 &&
             g_seq_format[0] == EFX_TEX_FORMAT_INDEXED8 &&
             g_seq_filter[0] == EFX_FILTER_NEAREST &&
             g_seq_mipmaps[0] == 0 &&
             g_seq_format[1] == EFX_TEX_FORMAT_INDEXED8 &&
             g_seq_filter[1] == EFX_FILTER_NEAREST;
    end_js();
    return ok ? 0 : fail("indexed texture format/filter propagation");
}

static int palette_js(void) {
    const char *code =
        T_HELPER
        "var colors = [];"
        "for (var i = 0; i < 256; i++) {"
        "  colors.push([i / 255, (255 - i) / 255, 0.5, 1]);"
        "}"
        "var colors3 = colors.map(function (c) { return [c[0], c[1], c[2]]; });"
        "efx.graphics.setPalette(2, colors);"
        "efx.graphics.setPalette(3, colors3);"
        "if (efx.setPalette !== undefined) throw new Error('root alias');"
        "t(function () { efx.graphics.setPalette(-1, colors); }, RangeError);"
        "t(function () { efx.graphics.setPalette(256, colors); }, RangeError);"
        "t(function () { efx.graphics.setPalette(1.5, colors); }, RangeError);"
        "t(function () { efx.graphics.setPalette('1', colors); }, TypeError);"
        "t(function () { efx.graphics.setPalette(1, 'x'); }, TypeError);"
        "t(function () { efx.graphics.setPalette(1, colors.slice(0, 255)); }, RangeError);"
        "var bad = colors.slice(); bad[0] = [1, 2];"
        "t(function () { efx.graphics.setPalette(2, bad); }, RangeError);";
    REQUIRE(!ok_js(code), "palette js");
    const uint8_t *p = efx_render_palette_data();
    /* row 0 stayed at the default grayscale ramp */
    REQUIRE(p[0] == 0 && p[3] == 255 && p[200 * 4] == 200,
            "default row changed");
    /* row 2 was written and the failed setPalette left it intact */
    const uint8_t *r2 = p + (size_t)2 * 256 * 4;
    REQUIRE(r2[0] == 0 && r2[1] == 255 && r2[2] == 128 && r2[3] == 255 &&
                r2[4] == 1 && r2[5] == 254,
            "palette row 2 values");
    /* 3-component colors are opaque */
    const uint8_t *r3 = p + (size_t)3 * 256 * 4;
    REQUIRE(r3[3] == 255 && r3[0] == 0 && r3[1] == 255, "3-component alpha");
    end_js();
    return 0;
}

static int palette_draw_js(void) {
    const char *code =
        T_HELPER
        "var img = efx.graphics.createImageData(2, 2,"
        "  new Uint8Array([0, 1, 2, 3]), { format: 'indexed8' });"
        "var tex = efx.graphics.createTexture(img);"
        "efx.graphics.drawQuad(tex, 0, 0, { palette: 7 });"
        "efx.graphics.drawSprites(tex, [{ x: 0, y: 0, size: [2, 2] }],"
        "  { palette: 8 });"
        "efx.graphics.drawBillboard(tex, [0, 0, 3], { palette: 9 });"
        "var ps = efx.graphics.createParticleSystem(tex, 4, 1, { palette: 4 });"
        "ps.emit(1); efx.graphics.drawParticles(ps);"
        "ps.set({ palette: 5 }); efx.graphics.drawParticles(ps);"
        "efx.graphics.drawQuad(tex, 0, 0);"
        "t(function () { efx.graphics.drawQuad(tex, 0, 0, { palette: 1.5 }); }, RangeError);"
        "t(function () { efx.graphics.drawQuad(tex, 0, 0, { palette: 'x' }); }, TypeError);"
        "t(function () {"
        "  efx.graphics.drawSprites(tex, [{ x: 0, y: 0 }], { palette: 256 });"
        "}, RangeError);"
        "t(function () {"
        "  efx.graphics.drawBillboard(tex, [0, 0, 0], { palette: -1 });"
        "}, RangeError);"
        "t(function () { ps.set({ palette: 300 }); }, RangeError);"
        "efx.graphics.drawParticles(ps);"
        "ps.destroy(); tex.destroy(); img.destroy();";
    REQUIRE(!ok_js(code), "palette draw js");
    REQUIRE(rec_count() == 7, "palette draw record count");
    const efx_record *r = efx_render_records(NULL);
    REQUIRE(r[0].type == EFX_RECORD_QUAD && r[0].u.quad.palette == 7,
            "drawQuad palette");
    REQUIRE(r[1].type == EFX_RECORD_QUAD && r[1].u.quad.palette == 8,
            "drawSprites palette");
    REQUIRE(r[2].type == EFX_RECORD_BILLBOARD &&
                r[2].u.billboard.palette == 9, "drawBillboard palette");
    REQUIRE(r[3].type == EFX_RECORD_PARTICLES &&
                r[3].u.particles.palette == 4, "particle palette snapshot");
    REQUIRE(r[4].type == EFX_RECORD_PARTICLES &&
                r[4].u.particles.palette == 5, "particle palette set");
    REQUIRE(r[5].type == EFX_RECORD_QUAD && r[5].u.quad.palette == 0,
            "drawQuad default palette");
    REQUIRE(r[6].type == EFX_RECORD_PARTICLES &&
                r[6].u.particles.palette == 5,
            "failed particle set mutated palette");
    end_js();
    return 0;
}

static int indexed_material_js(void) {
    const char *code =
        T_HELPER
        "var idx = efx.graphics.createImageData(2, 2,"
        "  new Uint8Array([0, 1, 2, 3]), { format: 'indexed8' });"
        "var itex = efx.graphics.createTexture(idx);"
        "var rgb = efx.graphics.createTexture("
        "  efx.graphics.createImageData(2, 2, new Uint8Array(16)));"
        "var surf = { positions: [0,0,0, 1,0,0, 0,1,0], indices: [0,1,2] };"
        "t(function () {"
        "  efx.graphics.createMeshData([surf],"
        "    [{ diffuse: { color: [1,1,1,1], map: itex } }]);"
        "}, TypeError);"
        "t(function () {"
        "  efx.graphics.createMeshData([surf], [{ alphaMask: itex }]);"
        "}, TypeError);"
        "var md = efx.graphics.createMeshData([surf],"
        "  [{ diffuse: { color: [1,1,1,1], map: rgb } }]);"
        "var mesh = efx.graphics.createMesh(md);"
        "t(function () {"
        "  mesh.setSurfaceMaterial(0,"
        "    { diffuse: { color: [1,1,1,1], map: itex } });"
        "}, TypeError);"
        "t(function () {"
        "  mesh.setSurfaceMaterial(0, { alphaMask: itex });"
        "}, TypeError);"
        "mesh.setSurfaceMaterial(0,"
        "  { diffuse: { color: [1,1,1,1], map: rgb } });"
        "mesh.destroy(); md.destroy(); rgb.destroy(); itex.destroy();"
        "idx.destroy();";
    REQUIRE(!ok_js(code), "indexed material map rejection");
    end_js();
    return 0;
}

static int indexed_png_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) return fail("runtime");
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_RES_FIXTURES, &err);
    REQUIRE(res, "open fixtures");
    efx_runtime_set_resource(g_rt, res);
    const char *code =
        "function kind(fn) { try { fn(); } catch (e) {"
        "  if (e instanceof TypeError) return 'TypeError';"
        "  if (e instanceof RangeError) return 'RangeError';"
        "  if (e instanceof Error) return 'Error'; return 'other'; }"
        "  return 'none'; }"
        "var res = efx.graphics.loadIndexedImage('indexed.png');"
        "if (res.image.width !== 5 || res.image.height !== 5)"
        "  throw new Error('indexed dims');"
        "if (res.palette.length !== 256) throw new Error('palette length');"
        "if (Math.abs(res.palette[0][0] - 1) > 1e-6 ||"
        "    res.palette[0][1] !== 0 || res.palette[0][3] !== 1)"
        "  throw new Error('palette entry 0');"
        "if (Math.abs(res.palette[1][1] - 1) > 1e-6 ||"
        "    Math.abs(res.palette[1][3] - 128 / 255) > 1e-5)"
        "  throw new Error('palette trns');"
        "if (res.palette[6][3] !== 0) throw new Error('unused palette alpha');"
        "efx.graphics.setPalette(0, res.palette);"
        "var tex = efx.graphics.createTexture(res.image);"
        "if (tex.width !== 5 || tex.height !== 5) throw new Error('tex dims');"
        "efx.graphics.drawQuad(tex, 0, 0, { palette: 0 });"
        "if (kind(function () { efx.graphics.loadIndexedImage('test_rgba.png'); })"
        "    !== 'Error') throw new Error('rgba png accepted');"
        "if (kind(function () { efx.graphics.loadIndexedImage('indexed_interlaced.png'); })"
        "    !== 'Error') throw new Error('interlaced accepted');"
        "if (kind(function () { efx.graphics.loadIndexedImage('indexed_4bit.png'); })"
        "    !== 'Error') throw new Error('4-bit accepted');"
        "if (kind(function () { efx.graphics.loadIndexedImage('indexed_truncated.png'); })"
        "    !== 'Error') throw new Error('truncated accepted');"
        "if (kind(function () { efx.graphics.loadIndexedImage('missing.png'); })"
        "    !== 'Error') throw new Error('missing not Error');"
        "if (kind(function () { efx.graphics.loadIndexedImage(5); })"
        "    !== 'TypeError') throw new Error('bad path not TypeError');"
        "tex.destroy(); res.image.destroy();";
    int rc = efx_runtime_eval_string(g_rt, "test", code);
    int ok = rc == 0 && rec_count() == 1;
    if (ok) {
        const efx_record *r = efx_render_records(NULL);
        ok = r[0].type == EFX_RECORD_QUAD &&
             efx_render_texture_format(r[0].u.quad.texture) ==
                 EFX_TEX_FORMAT_INDEXED8;
        const uint8_t *p = efx_render_palette_data();
        ok = ok && p[0] == 255 && p[1] == 0 && p[3] == 255 &&
             p[4] == 0 && p[5] == 255 && p[7] == 128 &&
             p[6 * 4 + 3] == 0;
    }
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_resource_close(res);
    return ok ? 0 : fail("indexed png js");
}

/* F12: the efx.physics surface — world config, bodies, contacts, character,
 * queries, validation, and destroy/use-after-destroy safety */
static int physics_js(void) {
    const char *code =
        "efx.physics.clear();"
        "if (Math.abs(efx.physics.gravity[1] + 9.81) > 0.001) throw new Error('gravity default');"
        "efx.physics.gravity = [0, -10, 0];"
        "if (efx.physics.gravity[1] !== -10) throw new Error('gravity set');"
        "if (efx.physics.iterations !== 8) throw new Error('iter default');"
        "efx.physics.iterations = 12;"
        "try { efx.physics.gravity = [0, 1]; throw new Error('no'); } catch(e){ if(!(e instanceof RangeError)) throw e; }"
        "try { efx.physics.iterations = 0; throw new Error('no'); } catch(e){ if(!(e instanceof RangeError)) throw e; }"
        "const ground = efx.physics.createBody({ type: 'box', size: [10,1,10] }, { position: [0,-0.5,0] });"
        "const box = efx.physics.createBody({ type: 'box', size: [1,1,1] }, { dynamic: true, mass: 1, position: [0,1,0] });"
        "for (let i=0;i<180;i++) efx.physics.step(1/60);"
        "const cs = box.contacts;"
        "if (cs.length < 1) throw new Error('no contact');"
        "if (cs[0].body !== ground) throw new Error('contact identity');"
        "if (cs[0].normal[1] < 0.9) throw new Error('contact normal');"
        "const tf = box.transform;"
        "if (tf.length !== 16 || tf[12] !== box.position[0] || tf[13] !== box.position[1]) throw new Error('transform');"
        "if (Math.abs(box.position[1] - 0.5) > 0.06) throw new Error('rest y ' + box.position[1]);"
        "box.velocity = [1,0,0];"
        "if (box.velocity[0] !== 1) throw new Error('velocity set');"
        "box.applyImpulse([0,2,0]);"
        "if (box.velocity[1] < 1.9) throw new Error('impulse');"
        "const ch = efx.physics.createCharacter(0.4, 1.8, { position: [0,1,0] });"
        "const mr = ch.moveAndSlide([0,-0.5,0]);"
        "if (!mr.onFloor) throw new Error('char floor');"
        "if (typeof ch.onFloor !== 'boolean') throw new Error('onFloor');"
        "ch.velocity = [1,2,3];"
        "if (ch.velocity[2] !== 3) throw new Error('char velocity');"
        "const hit = efx.physics.raycast([0,5,0],[0,-1,0], 20);"
        "if (!hit || !hit.body) throw new Error('raycast');"
        "try { efx.physics.raycast([0,0,0],[1,0,0], undefined); throw new Error('no'); } catch(e){ if(!(e instanceof TypeError)) throw e; }"
        "const ov = efx.physics.overlap({ type:'sphere', radius: 1 }, { position: [0,0.5,0] });"
        "if (ov.length < 1) throw new Error('overlap');"
        "const sc = efx.physics.shapeCast({ type:'sphere', radius: 0.5 }, [0,5,0], [0,-4,0]);"
        "if (!sc || sc.fraction < 0 || sc.fraction > 1) throw new Error('shapecast');"
        "try { efx.physics.createBody({ type:'sphere', radius: 0 }); throw new Error('no'); } catch(e){ if(!(e instanceof RangeError)) throw e; }"
        "try { efx.physics.createBody({ type:'nope' }); throw new Error('no'); } catch(e){ if(!(e instanceof TypeError)) throw e; }"
        "try { efx.physics.createBody({ type:'sphere', radius: 1, bogus: 1 }); throw new Error('no'); } catch(e){ if(!(e instanceof TypeError)) throw e; }"
        "try { efx.physics.createBody({ type:'sphere', radius: 1 }, { dynamic: true, mass: 0 }); throw new Error('no'); } catch(e){ if(!(e instanceof RangeError)) throw e; }"
        "try { efx.physics.createCharacter(0.4, 0.5); throw new Error('no'); } catch(e){ if(!(e instanceof RangeError)) throw e; }"
        "box.destroy(); box.destroy();"
        "try { box.position; throw new Error('no'); } catch(e){ if(!(e instanceof TypeError)) throw e; }"
        "ch.destroy();"
        "efx.physics.clear();";
    REQUIRE(!ok_js(code), "physics js snippet");
    end_js();
    return 0;
}

/* color value acceptance: 3-component arrays are opaque everywhere */
static int color_tolerance_js(void) {
    const char *code =
        "const tex = efx.graphics.whiteTexture;"
        "efx.graphics.drawQuad(tex, 0, 0, { size: [4,4], color: [1, 0.5, 0] });"
        "efx.graphics.setClearColor([0.1, 0.2, 0.3]);"
        "const md = efx.graphics.createMeshData([{ positions: [0,0,0, 1,0,0, 0,1,0] }],"
        "  [{ diffuse: { color: [0.2, 0.3, 0.4] } }]);"
        "const mesh = efx.graphics.createMesh(md);"
        "efx.graphics.drawMesh(mesh, { color: [1, 0, 0] });"
        "efx.graphics.setLight(0, { pos: [0,1,0], color: [1, 0, 0] });"
        "efx.graphics.setDirectionalLight({ dir: [0,-1,0], color: [1, 1, 1] });"
        "try { efx.graphics.drawQuad(tex, 0, 0, { color: [1, 0] }); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof RangeError)) throw e; }"
        "try { efx.graphics.setClearColor('red'); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof TypeError)) throw e; }"
        "try { efx.graphics.drawQuad(tex, 0, 0, { color: [1, NaN, 0] }); throw new Error('no'); }"
        "catch (e) { if (!(e instanceof RangeError)) throw e; }"
        "mesh.destroy(); md.destroy();";
    REQUIRE(!ok_js(code), "color tolerance snippet");
    float rgba[4];
    efx_render_clear_color(rgba);
    REQUIRE(rgba[0] > 0.09f && rgba[0] < 0.11f && rgba[3] == 1.0f,
            "3-component clear color defaults alpha 1");
    end_js();
    return 0;
}

/* physics ergonomics: body/character teleport (setPosition) */
static int set_position_js(void) {    const char *code =
        "efx.physics.clear();"
        "efx.physics.gravity = [0, -10, 0];"
        "const ground = efx.physics.createBody({ type: 'box', size: [10,1,10] }, { position: [0,-0.5,0] });"
        "const box = efx.physics.createBody({ type: 'box', size: [1,1,1] }, { dynamic: true, mass: 1, position: [0,1,0] });"
        "for (let i=0;i<120;i++) efx.physics.step(1/60);"
        "if (Math.abs(box.position[1] - 0.5) > 0.06) throw new Error('rest ' + box.position[1]);"
        /* teleport: instant placement, velocity cleared, then falls */
        "box.setPosition([5, 4, 0]);"
        "if (box.position[0] !== 5 || box.position[1] !== 4) throw new Error('teleport pos');"
        "if (box.velocity[0] !== 0 || box.velocity[1] !== 0 || box.velocity[2] !== 0) throw new Error('teleport vel');"
        "efx.physics.step(1/60);"
        "if (!(box.position[1] < 4)) throw new Error('does not fall after teleport');"
        /* character teleport clears velocity too */
        "const ch = efx.physics.createCharacter(0.4, 1.8, { position: [0,1,0] });"
        "ch.velocity = [1,0,0];"
        "ch.setPosition([2, 3, 0]);"
        "if (ch.position[0] !== 2 || ch.position[1] !== 3) throw new Error('char teleport');"
        "if (ch.velocity[0] !== 0) throw new Error('char teleport vel');"
        /* static/sensor bodies relocate (relocatable triggers) */
        "const trigger = efx.physics.createBody({ type: 'sphere', radius: 1 }, { sensor: true, position: [0,0,0] });"
        "trigger.setPosition([9, 0, 0]);"
        "if (trigger.position[0] !== 9) throw new Error('static teleport');"
        /* validation + destroyed receiver */
        "try { box.setPosition('x'); throw new Error('no'); } catch(e){ if(!(e instanceof TypeError)) throw e; }"
        "try { box.setPosition([1,2]); throw new Error('no'); } catch(e){ if(!(e instanceof RangeError)) throw e; }"
        "try { box.setPosition([1, NaN, 0]); throw new Error('no'); } catch(e){ if(!(e instanceof RangeError)) throw e; }"
        "ch.destroy(); trigger.destroy(); box.destroy();"
        "try { box.setPosition([0,0,0]); throw new Error('no'); } catch(e){ if(!(e instanceof TypeError)) throw e; }"
        "efx.physics.clear();";
    REQUIRE(!ok_js(code), "setPosition snippet");
    end_js();
    return 0;
}

/* physics.debugDraw: one unlit record per live collider, options validated */
static int physics_debug_draw_js(void) {
    REQUIRE(!ok_js(
        "efx.physics.clear();"
        "efx.physics.createBody({ type: 'box', size: [1,1,1] }, { position: [0,1,0] });"
        "efx.physics.createBody({ type: 'sphere', radius: 1 }, { dynamic: true, mass: 1, position: [2,1,0] });"
        "efx.physics.createCharacter(0.4, 1.8, { position: [4,1,0] });"),
        "debugDraw setup");
    int before = rec_count();
    REQUIRE(efx_runtime_eval_string(g_rt, "dd-default",
        "efx.physics.debugDraw();") == 0, "debugDraw default");
    if (rec_count() - before != 3) {
        end_js();
        return fail("expected 3 debug records (body, body, character)");
    }
    int after_default = rec_count();
    REQUIRE(efx_runtime_eval_string(g_rt, "dd-opts",
        "efx.physics.debugDraw({ color: [1, 0, 0] });"       /* 3-component */
        "efx.physics.debugDraw({ color: [1,0,0,0.5], alpha: 0.2 });"
        "try { efx.physics.debugDraw({ bogus: 1 }); throw new Error('no'); }"
        "catch(e){ if(!(e instanceof TypeError)) throw e; }"
        "try { efx.physics.debugDraw({ alpha: 2 }); throw new Error('no'); }"
        "catch(e){ if(!(e instanceof RangeError)) throw e; }"
        "try { efx.physics.debugDraw({ alpha: 'x' }); throw new Error('no'); }"
        "catch(e){ if(!(e instanceof TypeError)) throw e; }"
        "try { efx.physics.debugDraw(5); throw new Error('no'); }"
        "catch(e){ if(!(e instanceof TypeError)) throw e; }") == 0, "debugDraw options");
    if (rec_count() - after_default != 6) {
        end_js();
        return fail("expected 6 more records for the two option calls");
    }
    /* destroyed colliders are skipped; cleared world records nothing */
    int after_opts = rec_count();
    REQUIRE(efx_runtime_eval_string(g_rt, "dd-clear",
        "efx.physics.clear();"
        "efx.physics.debugDraw();") == 0, "debugDraw cleared");
    if (rec_count() != after_opts) {
        end_js();
        return fail("cleared world must record nothing");
    }
    end_js();
    return 0;
}

/* destroy() on every non-Texture resource class returns without leaving an
 * exception pending on the context (invisible to scripts, so asserted here) */
static int destroy_no_pending_exception(void) {    static const struct {
        const char *root;
        const char *expr;
    } rows[] = {
        {NULL, "efx.graphics.createImageData(1, 1, new Uint8Array(4))"},
        {NULL, "efx.graphics.createMeshData([{ positions: [0,0,0, 1,0,0, 0,1,0] }])"},
        {NULL, "efx.graphics.createMesh(efx.graphics.createMeshData([{ positions: [0,0,0, 1,0,0, 0,1,0] }]))"},
        {NULL, "efx.graphics.createRenderTarget(8, 8)"},
        {EFX_RES_FIXTURES, "efx.graphics.loadFontData('font.ttf')"},
        {EFX_RES_FIXTURES, "efx.graphics.createFont(efx.graphics.loadFontData('font.ttf'), 16)"},
        {NULL, "efx.graphics.createParticleSystem(efx.graphics.whiteTexture, 4, 1)"},
        {EFX_AUDIO_FIXTURES, "efx.audio.loadAudioData('tone.wav')"},
        {EFX_AUDIO_FIXTURES, "efx.audio.loadAudioStream('tone.mp3')"},
        {EFX_AUDIO_FIXTURES, "efx.audio.playAudio(efx.audio.loadAudioData('tone.wav'))"},
    };
    int failures = 0;
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        efx_render_install_sink(&g_sink);
        efx_render_reset_state();
        efx_render_set_viewport(1024, 600);
        efx_render_begin_frame();
        g_rt = efx_runtime_new(NULL, 0);
        if (!g_rt) return fail("runtime");
        efx_resource *res = NULL;
        if (rows[i].root) {
            int err = EFX_RESOURCE_OK;
            res = efx_resource_open(rows[i].root, &err);
            REQUIRE(res, "open fixtures");
            efx_runtime_set_resource(g_rt, res);
        }
        char code[256];
        snprintf(code, sizeof(code), "globalThis.r = %s;", rows[i].expr);
        JSContext *ctx = efx_runtime_context(g_rt);
        int created = efx_runtime_eval_string(g_rt, "test", code) == 0 &&
                      !JS_HasException(ctx);
        JSValue glob = JS_GetGlobalObject(ctx);
        JSValue r = JS_GetPropertyStr(ctx, glob, "r");
        JSValue fn = JS_GetPropertyStr(ctx, r, "destroy");
        JSValue ret = JS_Call(ctx, fn, r, 0, NULL);
        int threw = JS_IsException(ret);
        int pending = JS_HasException(ctx);
        JS_FreeValue(ctx, ret);
        JS_FreeValue(ctx, fn);
        JS_FreeValue(ctx, r);
        JS_FreeValue(ctx, glob);
        end_js();
        efx_resource_close(res);
        if (!created || threw || pending) {
            fprintf(stderr, "%s: %s\n", rows[i].expr,
                    !created ? "create failed"
                             : threw ? "destroy threw"
                                     : "exception pending after destroy");
            failures++;
        }
    }
    return failures ? fail("destroy left an exception pending") : 0;
}

/* ADR 0050/0051 guard: efx.graphics holds exactly the 35 functions plus the
 * whiteTexture property; efx.math/efx.io/efx.color hold exactly their
 * members; efx.args is a read-only array; the root keeps only the lifecycle
 * members and the domain sub-namespaces. */
static int graphics_ns_js(void) {
    int rc = run_js(
        "var g = efx.graphics;"
        "if (!g || typeof g !== 'object') throw new Error('efx.graphics missing');"
        "var names = ['beginRenderTarget', 'createFont', 'createImageData',"
        "  'createMesh', 'createMeshData', 'createParticleSystem',"
        "  'createRenderTarget', 'createTexture', 'drawBillboard', 'drawMesh',"
        "  'drawParticles', 'drawCircle', 'drawPolygon', 'drawQuad', 'drawRect',"
        "  'drawLine', 'drawSprites', 'drawText',"
        "  'endRenderTarget', 'loadAnimationLibrary', 'loadFontData',"
        "  'loadGltf', 'loadImage', 'loadIndexedImage', 'loadMeshData',"
        "  'makeCapsule', 'makeCube', 'makeHeightfield', 'makePlane',"
        "  'makeSphere',"
        "  'screenRay',"
        "  'setAmbientLight', 'setBlendMode', 'setCamera2D', 'setCamera3D',"
        "  'setClearColor', 'setClipRect', 'setDirectionalLight', 'setFog',"
        "  'setLight', 'setPalette', 'setPostEffects', 'setRenderScale', 'setShadows',"
        "  'setViewport3D'];"
        "for (var i = 0; i < names.length; i++) {"
        "  if (typeof g[names[i]] !== 'function')"
        "    throw new Error('efx.graphics missing ' + names[i]);"
        "  if (names[i] in efx) throw new Error('root alias remains: ' + names[i]);"
        "}"
        "if (g.measureText !== undefined || g.poseMesh !== undefined ||"
        "    g.setMeshSurfaceMaterial !== undefined ||"
        "    g.setAnimationLibrary !== undefined)"
        "  throw new Error('removed graphics functions remain');"
        "if (!('whiteTexture' in g)) throw new Error('efx.graphics.whiteTexture missing');"
        "if (g.whiteTexture.width !== 1 || g.whiteTexture.height !== 1)"
        "  throw new Error('whiteTexture dims');"
        "if ('whiteTexture' in efx) throw new Error('root whiteTexture remains');"
        "if (Object.getOwnPropertyNames(g).length !== names.length + 1)"
        "  throw new Error('unexpected efx.graphics members');"
        "var m = efx.math;"
        "if (!m) throw new Error('efx.math missing');"
        "var mn = ['mat4', 'vec3', 'quat', 'clamp', 'lerp'];"
        "for (i = 0; i < mn.length; i++) {"
        "  var want = i < 3 ? 'object' : 'function';"
        "  if (typeof m[mn[i]] !== want)"
        "    throw new Error('efx.math missing or mistyped: ' + mn[i]);"
        "  if (mn[i] in efx) throw new Error('root math alias remains: ' + mn[i]);"
        "}"
        "if (Object.getOwnPropertyNames(m).length !== mn.length)"
        "  throw new Error('unexpected efx.math members');"
        "var io = efx.io;"
        "if (!io) throw new Error('efx.io missing');"
        "var ion = ['loadText', 'loadData'];"
        "for (i = 0; i < ion.length; i++) {"
        "  if (typeof io[ion[i]] !== 'function')"
        "    throw new Error('efx.io missing ' + ion[i]);"
        "  if (ion[i] in efx) throw new Error('root io alias remains: ' + ion[i]);"
        "}"
        "if (Object.getOwnPropertyNames(io).length !== ion.length)"
        "  throw new Error('unexpected efx.io members');"
        "var c = efx.color;"
        "if (!c) throw new Error('efx.color missing');"
        "var cn = ['aqua', 'black', 'blue', 'fuchsia', 'gray', 'green', 'lime',"
        "  'maroon', 'navy', 'olive', 'purple', 'red', 'silver', 'teal',"
        "  'white', 'yellow', 'transparent'];"
        "for (i = 0; i < cn.length; i++) {"
        "  var v = c[cn[i]];"
        "  if (!Array.isArray(v) || v.length !== 4) throw new Error('bad color ' + cn[i]);"
        "  if (!Object.isFrozen(v)) throw new Error('unfrozen color ' + cn[i]);"
        "}"
        "if (Object.getOwnPropertyNames(c).length !== cn.length)"
        "  throw new Error('unexpected efx.color members');"
        "if (c.white[0] !== 1 || c.white[1] !== 1 || c.white[2] !== 1 || c.white[3] !== 1)"
        "  throw new Error('color.white wrong');"
        "if (c.gray[0] !== 0.5 || c.green[1] !== 0.5 || c.silver[0] !== 0.75)"
        "  throw new Error('color level wrong');"
        "if (c.transparent[3] !== 0) throw new Error('transparent wrong');"
        "if (typeof efx.args === 'function') throw new Error('args still a function');"
        "if (!Array.isArray(efx.args)) throw new Error('args not an array');"
        "if (efx.args.length !== 0) throw new Error('args not empty');"
        "var root = ['log', 'quit', 'args', 'registerUpdateHook',"
        "  'registerRenderHook', 'math', 'io', 'color', 'keyboard', 'mouse',"
        "  'window', 'physics', 'gamepad', 'audio', 'graphics', 'noise',"
        "  'video', 'time'];"
        "for (i = 0; i < root.length; i++) {"
        "  if (!(root[i] in efx)) throw new Error('root missing ' + root[i]);"
        "}"
        "var gone = ['whiteTexture', 'loadText', 'mat4', 'vec3', 'quat'];"
        "for (i = 0; i < gone.length; i++) {"
        "  if (gone[i] in efx) throw new Error('root alias remains: ' + gone[i]);"
        "}"
        "if (Object.getOwnPropertyNames(efx).length !== root.length)"
        "  throw new Error('unexpected root members: ' +"
        "    Object.getOwnPropertyNames(efx).join(','));");
    end_js();
    return rc == 0 ? 0 : fail("namespace shape");
}

/* ---------------------------------------------- video-playback (ADR 0063) */

#ifndef EFX_VIDEO_FIXTURES
#define EFX_VIDEO_FIXTURES "tests/fixtures/video"
#endif

static int video_eval(const char *code) {
    if (efx_runtime_eval_string(g_rt, "test", code) != 0) {
        fprintf(stderr, "video snippet raised: %.120s\n", code);
        return 1;
    }
    return 0;
}

static int video_js(void) {
    efx_render_install_sink(&g_sink);
    efx_render_reset_state();
    efx_render_set_viewport(1024, 600);
    efx_render_begin_frame();
    g_rt = efx_runtime_new(NULL, 0);
    if (!g_rt) return fail("runtime");
    int err = EFX_RESOURCE_OK;
    efx_resource *res = efx_resource_open(EFX_VIDEO_FIXTURES, &err);
    REQUIRE(res, "open video fixtures");
    efx_runtime_set_resource(g_rt, res);
    REQUIRE(!video_eval(
        "if (typeof efx.video.openVideo !== 'function') throw new Error('namespace');"
        "var vid = efx.video.openVideo('procedural.mpg', { loop: false });"
        "if (vid.width !== 64 || vid.height !== 64) throw new Error('dims');"
        "if (vid.currentTime !== 0 || vid.ended || vid.loop) throw new Error('initial');"
        "var tex = vid.texture;"
        "if (tex.width !== 64 || tex.height !== 64) throw new Error('texture size');"
        "var threw = 0; try { tex.destroy(); } catch (e) {"
        "  threw = (e instanceof TypeError) ? 1 : 2; }"
        "if (threw !== 1) throw new Error('texture destroy not refused');"
        "vid.play();"), "open + play");
    /* engine tick: 25 fps source, one 0.04 s tick = one frame per tick */
    for (int i = 0; i < 5; i++) {
        REQUIRE(efx_runtime_call_hook(g_rt, 1, 0.04) == EFX_HOOK_OK,
                "video tick");
    }
    REQUIRE(!video_eval(
        "if (Math.abs(vid.currentTime - 0.2) > 1e-6)"
        "  throw new Error('time ' + vid.currentTime);"
        "if (vid.ended) throw new Error('ended early');"), "after ticks");
    /* audio attached through the engine mixer (stream-voice slot taken) */
    REQUIRE(efx_audio_stream_voice_count() == 1, "pull voice not attached");
    /* play out to the end: non-looping ends and stops advancing */
    for (int i = 0; i < 25; i++) {
        REQUIRE(efx_runtime_call_hook(g_rt, 1, 0.04) == EFX_HOOK_OK,
                "playout tick");
    }
    REQUIRE(!video_eval(
        "if (!vid.ended) throw new Error('not ended');"
        "if (vid.currentTime !== vid.duration) throw new Error('end clamp');"
        "vid.play();" /* restart after ending */
        "if (vid.ended || vid.currentTime !== 0) throw new Error('restart');"),
        "end + restart");
    /* silent fixture: plays without attaching a voice */
    REQUIRE(!video_eval(
        "var s = efx.video.openVideo('silent.mpg', { loop: true });"
        "s.play();"), "silent open");
    for (int i = 0; i < 3; i++) {
        REQUIRE(efx_runtime_call_hook(g_rt, 1, 0.04) == EFX_HOOK_OK,
                "silent tick");
    }
    REQUIRE(efx_audio_stream_voice_count() == 1, "silent attached a voice");
    /* destroy: voice released, members refuse */
    REQUIRE(!video_eval(
        "vid.destroy();"
        "var e1 = 0; try { vid.play(); } catch (e) {"
        "  e1 = (e instanceof TypeError) ? 1 : 2; }"
        "if (e1 !== 1) throw new Error('destroyed play not TypeError');"
        "var e2 = 0; try { vid.texture; } catch (e) {"
        "  e2 = (e instanceof TypeError) ? 1 : 2; }"
        "if (e2 !== 1) throw new Error('destroyed texture not TypeError');"
        "s.destroy();"), "destroy");
    REQUIRE(efx_audio_stream_voice_count() == 0, "voices not released");
    REQUIRE(!video_eval(
        "var e = 0; try { efx.video.openVideo('procedural.png', {}); }"
        "catch (x) { e = (x instanceof Error && /MPEG-1/.test(x.message)) ? 1 : 2; }"
        "if (e !== 1) throw new Error('nonmpeg not rejected (' + e + ')');"),
        "non-mpeg rejection");
    efx_runtime_destroy(g_rt);
    g_rt = NULL;
    efx_render_end_frame();
    efx_render_shutdown();
    efx_render_install_sink(NULL);
    return 0;
}

static int noise_js(void) {    /* namespace membership (ADR 0050 rule): a member of efx, no free
     * globals, prelude-installed members present */
    REQUIRE(!ok_js(
        "if (typeof efx.noise !== 'object') throw new Error('namespace');"
        "for (var m of ['noise2', 'noise3', 'fill2', 'imageData']) {"
        "  if (typeof efx.noise[m] !== 'function') throw new Error(m);"
        "}"
        "if (typeof noise2 !== 'undefined') throw new Error('free global');"),
        "noise namespace");
    /* pinned determinism values through the full JS stack (same receipts
     * as efx_noise_tests, proving wire marshaling keeps exact bits) */
    REQUIRE(!ok_js(
        "var f = Math.fround;"
        "if (efx.noise.noise2(0.5, 0.25) !== f(0.687727332))"
        "  throw new Error('default query');"
        "if (efx.noise.noise2(0.5, 0.25,"
        "    {seed: 0, type: 'opensimplex2', frequency: 1, octaves: 1,"
        "     lacunarity: 2, gain: 0.5, warp: 'none'}) !== f(0.687727332))"
        "  throw new Error('explicit defaults');"
        "if (efx.noise.noise3(0.5, 0.25, 0.75) !== f(-0.853126228))"
        "  throw new Error('noise3');"
        "if (efx.noise.noise2(3, 4,"
        "    {type: 'cellular', seed: 9, frequency: 0.11}) !== f(-0.947269678))"
        "  throw new Error('cellular centered distance');"
        "if (efx.noise.noise2(12, 7,"
        "    {seed: 7, frequency: 0.05}) !== f(-0.218802363))"
        "  throw new Error('seeded');"),
        "pinned values");
    /* fill == repeated queries, octaves + warp in one native call */
    REQUIRE(!ok_js(
        "var b = new Float32Array(64);"
        "var o = {seed: 13, type: 'perlin', frequency: 0.04, octaves: 4};"
        "efx.noise.fill2(b, 8, 8, o);"
        "for (var y = 0; y < 8; y++) for (var x = 0; x < 8; x++) {"
        "  if (b[y * 8 + x] !== efx.noise.noise2(x, y, o))"
        "    throw new Error('fill != query at ' + x + ',' + y);"
        "}"),
        "fill contract");
    end_js();
    return 0;
}

static int noise_errors_js(void) {
    REQUIRE(!ok_js(
        T_HELPER
        "t(function () { efx.noise.noise2(0, 0, {type: 'worley'}); }, TypeError);"
        "t(function () { efx.noise.noise2(0, 0, {seed: 1.5}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {seed: -1}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {octaves: 0}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {octaves: 17}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {frequency: 0}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {frequency: -1}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {lacunarity: 0}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {gain: 2}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {gain: 0}); }, RangeError);"
        "t(function () { efx.noise.noise2(0, 0, {warp: 'zigzag'}); }, TypeError);"
        "t(function () { efx.noise.noise2(0, 0, {seedd: 1}); }, TypeError);"
        "t(function () { efx.noise.noise2(0, 0, 'x'); }, TypeError);"
        "t(function () { efx.noise.noise2('a', 0); }, TypeError);"
        "t(function () { efx.noise.fill2([1, 2], 2, 1); }, TypeError);"
        "t(function () {"
        "  efx.noise.fill2(new Float32Array(3), 2, 2);"
        "}, RangeError);"
        /* rejected fill leaves the buffer untouched */
        "var b = new Float32Array(4); b[0] = 7; b[3] = 9;"
        "t(function () { efx.noise.fill2(b, 3, 3); }, RangeError);"
        "if (b[0] !== 7 || b[3] !== 9) throw new Error('buffer mutated');"
        "t(function () { efx.noise.imageData(4, 4, {domain: [0, 0]}); },"
        " RangeError);"
        "t(function () { efx.noise.imageData(4, 4, {domain: 3}); },"
        " TypeError);"
        "t(function () { efx.noise.imageData(0, 4); }, RangeError);"),
        "noise validation");
    end_js();
    return 0;
}

static int noise_imagedata_js(void) {
    /* the helper composes fill2 + remap + createImageData: observable as a
     * live ImageData with the requested extent (byte-level mapping is the
     * golden scene's job) */
    REQUIRE(!ok_js(
        "var im = efx.noise.imageData(8, 5);"
        "if (im.width !== 8 || im.height !== 5) throw new Error('extent');"
        "im.destroy();"
        "var im2 = efx.noise.imageData(4, 4,"
        "  {seed: 9, type: 'cellular', domain: [-1, 0.15]});"
        "if (im2.width !== 4 || im2.height !== 4) throw new Error('extent2');"
        "im2.destroy();"),
        "imageData helper");
    /* alpha flag: strict boolean, accepted true/false, unknown keys still
     * rejected (byte placement is the golden scene's job) */
    REQUIRE(!ok_js(
        T_HELPER
        "var a = efx.noise.imageData(4, 4, {alpha: true});"
        "if (a.width !== 4 || a.height !== 4) throw new Error('alpha extent');"
        "a.destroy();"
        "var f = efx.noise.imageData(4, 4, {alpha: false});"
        "if (f.width !== 4 || f.height !== 4) throw new Error('false extent');"
        "f.destroy();"
        "t(function () { efx.noise.imageData(4, 4, {alpha: 'yes'}); },"
        " TypeError);"
        "t(function () { efx.noise.imageData(4, 4, {alpha: 1}); }, TypeError);"
        "t(function () { efx.noise.imageData(4, 4,"
        "  {alpha: true, seedd: 1}); }, TypeError);"),
        "imageData alpha flag");
    end_js();
    return 0;
}

/* mat4.transform (native), math.clamp/lerp, efx.time.now (script-api-
 * ergonomics); composition equivalence and the stall clamp */
static int math_time_js(void) {
    REQUIRE(!ok_js(
        T_HELPER
        "if (efx.math.clamp(5, 0, 3) !== 3) throw new Error('clamp hi');"
        "if (efx.math.clamp(-1, 0, 3) !== 0) throw new Error('clamp lo');"
        "if (efx.math.clamp(2, 0, 3) !== 2) throw new Error('clamp in');"
        "if (efx.math.lerp(0, 10, 0.25) !== 2.5) throw new Error('lerp');"
        "var m4 = efx.math.mat4;"
        "if (typeof m4.transform !== 'function') throw new Error('transform');"
        "var mx = m4.transform([1, 2, 3], 90, 0, 0, 2);"
        "if (!Array.isArray(mx) || mx.length !== 16) throw new Error('shape');"
        "var chain = m4.scale("
        "  m4.rotate(m4.rotate(m4.rotate("
        "    m4.translate(m4.identity(), [1, 2, 3]),"
        "    90, [0, 1, 0]), 0, [1, 0, 0]), 0, [0, 0, 1]), [2, 2, 2]);"
        "for (var i = 0; i < 16; i++) {"
        "  if (Math.abs(mx[i] - chain[i]) > 1e-9) throw new Error('compose ' + i);"
        "}"
        "var yawed = m4.transform([0, 0, 0], 90, 0, 0, 2);"
        "if (Math.abs(yawed[0]) > 1e-12 || yawed[1] !== 0 ||"
        "    Math.abs(yawed[2] + 2) > 1e-12) throw new Error('yaw col0');"
        "var t0 = efx.time.now;"
        "efx.time.now = 100;"
        "if (efx.time.now !== t0) throw new Error('time.now writable');"
        "t(function () { m4.transform(); }, TypeError);"
        "t(function () { m4.transform('x'); }, TypeError);"
        "t(function () { m4.transform([1, 2]); }, RangeError);"
        "t(function () { m4.transform([1, 2, 3], NaN); }, TypeError);"
        "t(function () { m4.transform([1, 2, 3], 0, 0, 0, 0); }, RangeError);"
        "t(function () { m4.transform([1, 2, 3], 0, 0, 0, [1, 0, 2]); },"
        " RangeError);"
        "globalThis.__t0 = efx.time.now;"),
        "math transform + clock surface");
    /* one clamped frame advance: +1s of raw dt becomes +0.05s of clock */
    efx_clock_begin_frame(1.0);
    REQUIRE(!ok_js(
        "if (Math.abs(efx.time.now - (globalThis.__t0 + 0.05)) > 1e-12)"
        "  throw new Error('clock clamp/advance');"),
        "clock clamp");
    end_js();
    return 0;
}

/* makePlane uvs tiling option: acceptance, defaults, and validation */
static int plane_uvs_js(void) {
    REQUIRE(!ok_js(
        T_HELPER
        "var m = efx.graphics.makePlane({ uvs: 2 });"
        "if (m.surfaceCount !== 1) throw new Error('surface');"
        "m.destroy();"
        "var m2 = efx.graphics.makePlane({ uvs: [2, 3] });"
        "m2.destroy();"
        "var m3 = efx.graphics.makePlane();"
        "m3.destroy();"
        "t(function () { efx.graphics.makePlane({ uvs: 0 }); }, RangeError);"
        "t(function () { efx.graphics.makePlane({ uvs: -1 }); }, RangeError);"
        "t(function () { efx.graphics.makePlane({ uvs: [2, 0] }); }, RangeError);"
        "t(function () { efx.graphics.makePlane({ uvs: 'big' }); }, TypeError);"
        "t(function () { efx.graphics.makePlane({ uvs: [1, 2, 3] }); },"
        " RangeError);"
        "t(function () { efx.graphics.makePlane({ bogus: 1 }); }, TypeError);"),
        "makePlane uvs");
    end_js();
    return 0;
}

/* screenRay: state guard, frame-space NDC mapping, plain-data return */
static int screen_ray_js(void) {
    REQUIRE(!ok_js(
        T_HELPER
        /* no 3D camera yet (state error: plain Error, not an argument error) */
        "try { efx.graphics.screenRay(320, 180);"
        "  throw new Error('screenRay without a 3D camera did not throw');"
        "} catch (e) {"
        "  if (e.message === 'screenRay without a 3D camera did not throw')"
        "    throw e;"
        "  if (e.message !== 'screenRay requires a 3D camera')"
        "    throw new Error('wrong message: ' + e.message);"
        "}"
        "efx.graphics.setCamera2D({ frame: [640, 360] });"
        "efx.graphics.setCamera3D([0, 0, 5], [0, 0, 0], 60);"), "setup");
    /* publish the frame like the platform driver does each frame */
    float frame_w = 0, frame_h = 0;
    efx_render_frame_extent(&frame_w, &frame_h);
    efx_input_set_frame(frame_w, frame_h);
    REQUIRE(efx_runtime_eval_string(g_rt, "screen-ray-geometry",
        "var r = efx.graphics.screenRay(320, 180);"
        "if (!r || !Array.isArray(r.origin) || !Array.isArray(r.direction))"
        "  throw new Error('shape');"
        "if (r.origin[0] !== 0 || r.origin[1] !== 0 || r.origin[2] !== 5)"
        "  throw new Error('origin');"
        "if (Math.abs(r.direction[0]) > 1e-6 || Math.abs(r.direction[1]) > 1e-6 ||"
        "    Math.abs(r.direction[2] + 1) > 1e-6) throw new Error('center dir');"
        "var len = Math.hypot(r.direction[0], r.direction[1], r.direction[2]);"
        "if (Math.abs(len - 1) > 1e-6) throw new Error('unit length');"
        /* frame-space mapping: the frame's top-left leans -x/+y */
        "var rm = efx.graphics.screenRay(0, 0);"
        "if (!(rm.direction[0] < -0.1)) throw new Error('top-left → -x');"
        "if (!(rm.direction[1] > 0.1)) throw new Error('top-left → +y');"
        "t(function () { efx.graphics.screenRay('a', 0); }, RangeError);"
        "t(function () { efx.graphics.screenRay(NaN, 0); }, RangeError);"
        "t(function () { efx.graphics.screenRay(1); }, TypeError);") == 0,
        "screenRay geometry");
    end_js();
    return 0;
}

/* pointer coordinates read through the active 2D frame (frame pixels);
   identity fallback when no frame was ever set; wheel never scaled */
static int frame_pointer_js(void) {
    REQUIRE(!ok_js(
        "globalThis.__ev = null;"
        "efx.mouse.onMove(function (e) { globalThis.__ev = e; });"
        "efx.graphics.setCamera2D({ frame: [640, 360] });"),
        "frame pointer setup");
    efx_input_set_window(1024, 600, 1.0f);
    float frame_w = 0, frame_h = 0;
    efx_render_frame_extent(&frame_w, &frame_h);
    efx_input_set_frame(frame_w, frame_h);
    efx_input_inject_mouse_move(500, 300, 8, 4);
    efx_input_begin_frame();
    REQUIRE(efx_runtime_dispatch_input(g_rt) == EFX_HOOK_OK, "dispatch");
    REQUIRE(efx_runtime_eval_string(g_rt, "frame-checks",
        "if (Math.abs(efx.mouse.position[0] - 312.5) > 1e-6 ||"
        "    Math.abs(efx.mouse.position[1] - 180) > 1e-6)"
        "  throw new Error('mapped position: ' + efx.mouse.position);"
        "if (Math.abs(efx.mouse.x - 312.5) > 1e-6 ||"
        "    Math.abs(efx.mouse.y - 180) > 1e-6)"
        "  throw new Error('mapped x/y');"
        "if (Math.abs(efx.mouse.delta[0] - 5) > 1e-6 ||"
        "    Math.abs(efx.mouse.delta[1] - 2.4) > 1e-5)"
        "  throw new Error('mapped delta: ' + efx.mouse.delta);"
        "if (Math.abs(globalThis.__ev.x - 312.5) > 1e-6 ||"
        "    Math.abs(globalThis.__ev.dx - 5) > 1e-6)"
        "  throw new Error('mapped event payload');"
        "if (efx.mouse.wheel[0] !== 0 || efx.mouse.wheel[1] !== 0)"
        "  throw new Error('wheel state');") == 0,
        "frame-mapped pointer");
    efx_input_end_frame();
    /* identity fallback: no frame published */
    efx_input_set_frame(0, 0);
    efx_input_inject_mouse_move(10, 20, 1, 2);
    efx_input_begin_frame();
    REQUIRE(efx_runtime_dispatch_input(g_rt) == EFX_HOOK_OK, "dispatch2");
    REQUIRE(efx_runtime_eval_string(g_rt, "fallback-checks",
        "if (efx.mouse.x !== 10 || efx.mouse.y !== 20)"
        "  throw new Error('fallback position');"
        "if (efx.mouse.delta[0] !== 1 || efx.mouse.delta[1] !== 2)"
        "  throw new Error('fallback delta');") == 0,
        "identity fallback");
    efx_input_end_frame();
    end_js();
    return 0;
}

/* engine-managed autoplay unlock: the first key-down / mouse-down fires the
   platform resume callback exactly once (audio capability) */
static int g_unlock_calls;
static void unlock_stub(void *ud) {
    (void)ud;
    g_unlock_calls++;
}

static int audio_unlock_js(void) {
    efx_input_reset();
    g_unlock_calls = 0;
    efx_input_set_gesture_callback(unlock_stub, NULL);
    int key = efx_input_key_id("space");
    efx_input_inject_key(key, 1, 0, 0);
    efx_input_inject_mouse_button(0, 1, 5, 5, 0);
    if (g_unlock_calls != 1) {
        efx_input_set_gesture_callback(NULL, NULL);
        return fail("unlock fires once on the first gesture");
    }
    efx_input_inject_key(key, 0, 0, 0);
    efx_input_inject_mouse_button(0, 0, 5, 5, 0);
    efx_input_set_gesture_callback(NULL, NULL);
    if (g_unlock_calls != 1) {
        return fail("no repeat unlock");
    }
    return 0;
}

static const efx_test_case cases[] = {
    EFX_CASE(graphics_ns_js),
    EFX_CASE(math_time_js),
    EFX_CASE(plane_uvs_js),
    EFX_CASE(screen_ray_js),
    EFX_CASE(frame_pointer_js),
    EFX_CASE(audio_unlock_js),
    EFX_CASE(color_tolerance_js),
    EFX_CASE(set_position_js),
    EFX_CASE(physics_debug_draw_js),
    EFX_CASE(white),
    EFX_CASE(quad_record),
    EFX_CASE(shape_fill_js),
    EFX_CASE(shape_stroke_js),
    EFX_CASE(shape_validation_js),
    EFX_CASE(size_derivation),
    EFX_CASE(origin_pivot),
    EFX_CASE(quad_validation),
    EFX_CASE(clip_rect_js),
    EFX_CASE(viewport3d_js),
    EFX_CASE(texture_size_getters),
    EFX_CASE(camera_snapshot),
    EFX_CASE(src_oob),
    EFX_CASE(budget),
    EFX_CASE(texture_lifecycle),
    EFX_CASE(blend_snapshot),
    EFX_CASE(default_camera),
    EFX_CASE(clear_color_js),
    EFX_CASE(hooks_registration),
    EFX_CASE(meshdata_js),
    EFX_CASE(meshdata_cap_js),
    EFX_CASE(heightfield_js),
    EFX_CASE(mesh_js),
    EFX_CASE(mesh_cull_js),
    EFX_CASE(camera3d_js),
    EFX_CASE(f4a_js),
    EFX_CASE(f4b_js),
    EFX_CASE(unlit_depth_js),
    EFX_CASE(toon_material_js),
    EFX_CASE(f5a_js),
    EFX_CASE(f5b_js),
    EFX_CASE(resource_js),
    EFX_CASE(createTexture_js),
    EFX_CASE(font_js),
    EFX_CASE(gltf_js),
    EFX_CASE(skin_js),
    EFX_CASE(pose_js),
    EFX_CASE(f15_js),
    EFX_CASE(repl_eval),
    EFX_CASE(input_js),
    EFX_CASE(gamepad_js),
    EFX_CASE(module_js),
    EFX_CASE(module_hooks_js),
    EFX_CASE(billboard_js),
    EFX_CASE(particles_js),
    EFX_CASE(sprites_js),
    EFX_CASE(indexed_image_js),
    EFX_CASE(texture_region_js),
    EFX_CASE(palette_js),
    EFX_CASE(palette_draw_js),
    EFX_CASE(indexed_material_js),
    EFX_CASE(indexed_png_js),
    EFX_CASE(physics_js),
    EFX_CASE(audio_js),
    EFX_CASE(noise_js),
    EFX_CASE(video_js),
    EFX_CASE(noise_errors_js),
    EFX_CASE(noise_imagedata_js),
    EFX_CASE(destroy_no_pending_exception),
    EFX_CASE(white_sinkless),
};

int main(int argc, char **argv) {
    return efx_test_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv);
}
