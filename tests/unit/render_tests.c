/*
 * Headless display-list unit tests (ADR 0019 record/assert gate).
 * Usage: efx_render_tests [<case-name>] ; exit 0 = pass.
 */
#include "render/render.h"
#include "render/render_shadow.h"
#include "render/skin.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../test_support.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* mock sink --------------------------------------------------------- */

static int g_tex_created, g_tex_destroyed, g_tex_updated;
static int g_last_tex_format = -1;
static int g_last_tex_filter = -1;
static int g_last_update_format = -1;
static efx_texture_update_region g_last_update_region;
static int g_mesh_created, g_mesh_destroyed;
static int g_rt_created, g_rt_destroyed;
static int g_last_mesh_surf_count;
static int g_last_mesh_vert_total;
static int g_last_mesh_index_total;
static int g_last_mesh_skinned_total;

static void *mock_create(void *ud, int w, int h, const uint8_t *rgba,
                         int wrap, int filter, int mipmaps, int dynamic,
                         int format) {
    (void)ud; (void)w; (void)h; (void)rgba; (void)wrap;
    (void)mipmaps; (void)dynamic;
    g_last_tex_format = format;
    g_last_tex_filter = filter;
    g_tex_created++;
    return malloc(8);
}

static void mock_destroy(void *ud, void *native) {
    (void)ud;
    g_tex_destroyed++;
    free(native);
}

static void mock_update(void *ud, void *native,
                        const efx_texture_update_region *region,
                        const uint8_t *rgba, int format) {
    (void)ud; (void)native; (void)rgba;
    if (region) {
        g_last_update_region = *region;
    }
    g_last_update_format = format;
    g_tex_updated++;
}

static void *mock_create_mesh(void *ud, const efx_mesh_gpu_surface *surfs,
                              int count) {
    (void)ud;
    g_mesh_created++;
    g_last_mesh_surf_count = count;
    g_last_mesh_vert_total = 0;
    g_last_mesh_index_total = 0;
    g_last_mesh_skinned_total = 0;
    for (int i = 0; i < count; i++) {
        if (surfs[i].vertex_count <= 0) {
            return NULL; /* bad surface: signal upload failure */
        }
        g_last_mesh_vert_total += surfs[i].vertex_count;
        g_last_mesh_index_total += surfs[i].index_count;
        g_last_mesh_skinned_total += surfs[i].skinned ? 1 : 0;
    }
    return malloc(8);
}

static void mock_destroy_mesh(void *ud, void *native) {
    (void)ud;
    g_mesh_destroyed++;
    free(native);
}

static void *mock_create_rt(void *ud, int w, int h) {
    (void)ud; (void)w; (void)h;
    g_rt_created++;
    return malloc(8);
}

static void mock_destroy_rt(void *ud, void *native) {
    (void)ud;
    g_rt_destroyed++;
    free(native);
}

static void install_mock_sink(void) {
    static const efx_render_sink sink = {
        NULL, mock_create, mock_destroy, mock_update, mock_create_mesh,
        mock_destroy_mesh, NULL, mock_create_rt, mock_destroy_rt,
    };
    efx_render_install_sink(&sink);
    g_tex_created = 0;
    g_tex_destroyed = 0;
    g_tex_updated = 0;
    memset(&g_last_update_region, 0, sizeof(g_last_update_region));
    g_mesh_created = 0;
    g_mesh_destroyed = 0;
    g_rt_created = 0;
    g_rt_destroyed = 0;
}

/* a two-surface fixture: surface 0 indexed with all attributes,
 * surface 1 positions-only non-indexed (design D1/D8) */
static efx_meshdata *make_two_surface_mesh(void) {
    static const float pos0[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    static const float nrm0[9] = {0, 0, 1, 0, 0, 1, 0, 0, 1};
    static const float uv0[6] = {0, 0, 1, 0, 0, 1};
    static const float col0[12] = {1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1};
    static const uint32_t idx0[3] = {0, 1, 2};
    static const float pos1[9] = {0, 0, 1, 1, 0, 1, 0, 1, 1};
    efx_surface_src src[2];
    memset(src, 0, sizeof(src));
    src[0].positions_len = 9;
    src[0].normals_len = 9;
    src[0].uvs_len = 6;
    src[0].colors_len = 12;
    src[0].indices_len = 3;
    src[0].positions = pos0;
    src[0].normals = nrm0;
    src[0].uvs = uv0;
    src[0].colors = col0;
    src[0].indices = idx0;
    src[1].positions_len = 9;
    src[1].positions = pos1;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(src, 2, &err);
    if (!md) {
        fprintf(stderr, "fixture create failed: %d\n", err);
    }
    return md;
}

/* cases -------------------------------------------------------------- */

static int compose_camera(void) {
    efx_camera2d cam = {640, 480, 320, 240, 1, 0};
    efx_affine m = efx_camera_matrix(&cam, 640, 480);
    /* center maps to center */
    float px = m.a * 320 + m.c * 240 + m.tx;
    float py = m.b * 320 + m.d * 240 + m.ty;
    if (!feq(px, 320) || !feq(py, 240)) return fail("center not fixed");
    /* zoom 2: visible world width halves; world x=480 (the new right edge)
       maps to the frame's right edge (640) */
    cam.zoom = 2;
    m = efx_camera_matrix(&cam, 640, 480);
    px = m.a * 480 + m.c * 240 + m.tx;
    py = m.b * 480 + m.d * 240 + m.ty;
    if (!feq(px, 640) || !feq(py, 240)) return fail("zoom pivot");
    /* rotation 90 clockwise (y-down): right of center -> below center */
    cam.zoom = 1;
    cam.rotation = 90;
    m = efx_camera_matrix(&cam, 640, 480);
    px = m.a * 420 + m.c * 240 + m.tx;
    py = m.b * 420 + m.d * 240 + m.ty;
    if (!feq(px, 320) || !feq(py, 340)) return fail("rotation pivot/direction");
    return 0;
}

static int compose_quad(void) {
    /* corner anchoring, identity transform */
    efx_affine m = efx_quad_matrix(10, 20, 50, 25, 0, 1);
    float px = m.a * 0 + m.c * 0 + m.tx;
    float py = m.b * 0 + m.d * 0 + m.ty;
    if (!feq(px, 10) || !feq(py, 20)) return fail("top-left anchor");
    px = m.a * 100 + m.c * 50 + m.tx;
    py = m.b * 100 + m.d * 50 + m.ty;
    if (!feq(px, 110) || !feq(py, 70)) return fail("bottom-right corner");
    /* rotation pivots on quad center */
    m = efx_quad_matrix(10, 20, 50, 25, 90, 1);
    px = m.a * 0 + m.c * 0 + m.tx;
    py = m.b * 0 + m.d * 0 + m.ty;
    if (!feq(px, 85) || !feq(py, -5)) return fail("rotation pivot center");
    /* scale pivots on quad center: corners at center ± (2*50, 2*25) */
    m = efx_quad_matrix(10, 20, 50, 25, 0, 2);
    px = m.a * 0 + m.c * 0 + m.tx;
    py = m.b * 0 + m.d * 0 + m.ty;
    if (!feq(px, -40) || !feq(py, -5)) return fail("scale pivot center");
    return 0;
}

static int value_snapshot(void) {
    install_mock_sink();
    efx_render_set_viewport(1024, 768);
    efx_camera2d cam = {640, 480, 320, 240, 1, 0};
    efx_render_set_camera(&cam);
    efx_render_quad(0, 0, 32, 32, 0, NULL, 0, 1, NULL, 0, 16, 16, EFX_BLEND_INHERIT, 0);
    efx_camera2d cam2 = {640, 480, 100, 100, 1, 0};
    efx_render_set_camera(&cam2);
    efx_render_quad(0, 0, 32, 32, 0, NULL, 0, 1, NULL, 0, 16, 16, EFX_BLEND_INHERIT, 0);

    /* camera at record time applies; second quad sees new camera */
    efx_affine expect = efx_camera_matrix(&cam, 640, 480);
    expect = efx_affine_mul(expect, efx_quad_matrix(0, 0, 16, 16, 0, 1));
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 2) return fail("record count");
    if (!feq(recs[0].u.quad.m.a, expect.a) ||
        !feq(recs[0].u.quad.m.tx, expect.tx))
        return fail("first quad uses first camera");
    if (feq(recs[1].u.quad.m.tx, expect.tx))
        return fail("second quad used old camera");
    /* keys: stable sort key = record index */
    if (recs[0].sort_key != 0 || recs[1].sort_key != 1) return fail("sort keys");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int default_camera_viewport(void) {
    install_mock_sink();
    efx_render_set_viewport(1024, 600);
    efx_render_quad(0, 0, 8, 8, 0, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (recs[0].u.quad.frame_w != 1024 || recs[0].u.quad.frame_h != 600)
        return fail("default frame = viewport");
    /* default view looks at frame center */
    if (!feq(recs[0].u.quad.m.a, 1) || !feq(recs[0].u.quad.m.tx, 0) ||
        !feq(recs[0].u.quad.m.ty, 0))
        return fail("default view identity");
    /* frame set through camera wins over viewport */
    efx_camera2d cam = {640, 480, 320, 240, 1, 0};
    efx_render_set_camera(&cam);
    efx_render_quad(0, 0, 8, 8, 0, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[1].u.quad.frame_w != 640 || recs[1].u.quad.frame_h != 480)
        return fail("explicit frame");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int blend_snapshot(void) {
    install_mock_sink();
    efx_render_quad(0, 0, 8, 8, 0, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    efx_render_set_blend(EFX_BLEND_ADDITIVE);
    efx_render_quad(0, 0, 8, 8, 0, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    if (efx_render_set_blend(99) == 0) return fail("invalid blend accepted");
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (recs[0].u.quad.blend != EFX_BLEND_ALPHA ||
        recs[1].u.quad.blend != EFX_BLEND_ADDITIVE)
        return fail("blend per record");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int record_budget(void) {
    static const efx_render_sink sink = {
        NULL, mock_create, mock_destroy, mock_update, mock_create_mesh,
        mock_destroy_mesh, NULL, mock_create_rt, mock_destroy_rt,
    };
    efx_render_install_sink(&sink);
    int pushed = 0;
    for (;;) {
        int rc = efx_render_quad(0, 0, 1, 1, 0, NULL, 0, 1, NULL, 0, 0.5f, 0.5f, EFX_BLEND_INHERIT, 0);
        if (rc == EFX_RENDER_ERR_BUDGET) break;
        if (rc != EFX_RENDER_OK) return fail("unexpected error in budget loop");
        pushed++;
        if (pushed > 1000000) return fail("budget never reached");
    }
    size_t max_records = EFX_RENDER_RECORD_BUDGET_BYTES / sizeof(efx_record);
    if ((size_t)pushed != max_records)
        return fail("budget capacity does not match the byte budget");
    efx_render_begin_frame();
    int count = 0;
    efx_render_records(&count);
    if (count != 0) return fail("rewind after budget stop");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int texture_lifecycle(void) {
    install_mock_sink();
    uint8_t px[4] = {255, 0, 0, 255};
    uint64_t t1 = efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!t1 || !efx_render_texture_alive(t1)) return fail("texture create");
    int w = 0, h = 0;
    efx_render_texture_size(t1, &w, &h);
    if (w != 2 || h != 2) return fail("texture size");
    /* deferred destroy: native alive until end_frame */
    if (efx_render_texture_destroy(t1) != EFX_RENDER_OK) return fail("destroy");
    if (efx_render_texture_alive(t1)) return fail("alive after destroy");
    if (g_tex_destroyed != 0) return fail("destroy not deferred");
    efx_render_end_frame();
    if (g_tex_destroyed != 1) return fail("deferred destroy not flushed");
    /* after the frame-end release the C handle is dead (JS wrapper layer
       supplies the documented idempotency via its own flag) */
    if (efx_render_texture_destroy(t1) == EFX_RENDER_OK)
        return fail("dead handle destroy");
    /* stale handle (generation bump) */
    uint64_t stale = t1;
    uint64_t t2 = efx_render_texture_create(1, 1, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!t2 || t2 == stale) return fail("handle reuse");
    if (efx_render_texture_alive(stale)) return fail("stale handle alive");
    if (efx_render_texture_destroy(stale) == EFX_RENDER_OK)
        return fail("stale destroy");
    /* white texture: permanent, usable, not destroyable */
    uint64_t white = efx_render_white_texture();
    if (!white || !efx_render_texture_alive(white)) return fail("white texture");
    if (efx_render_texture_destroy(white) != EFX_RENDER_ERR_PERMANENT)
        return fail("white destroy must be refused");
    efx_render_end_frame();
    efx_render_shutdown();
    efx_render_install_sink(NULL);
    /* after shutdown a sink-less white texture is still available (CPU-only,
       ADR 0052) */
    uint64_t white2 = efx_render_white_texture();
    if (!white2 || !efx_render_texture_alive(white2))
        return fail("white after shutdown (CPU-only)");
    efx_render_texture_size(white2, &w, &h);
    if (w != 1 || h != 1) return fail("white after shutdown size");
    return 0;
}

/* ADR 0057: efx_render_reset releases game-owned resources and re-applies
 * defaults while keeping the installed sink alive. */
static int render_reset(void) {
    install_mock_sink();
    uint8_t px[4] = {255, 0, 0, 255};
    uint64_t t1 = efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!t1 || !efx_render_texture_alive(t1)) return fail("create");
    float nondefault[4] = {0.2f, 0.3f, 0.4f, 1.0f};
    efx_render_set_clear_color(nondefault);
    if (g_tex_created != 1) return fail("create count");
    efx_render_reset();
    if (g_tex_destroyed != 1) return fail("reset did not release the texture");
    if (efx_render_texture_alive(t1)) return fail("stale texture alive");
    /* sink preserved: a new texture reaches the mock */
    uint64_t t2 = efx_render_texture_create(1, 1, px, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!t2) return fail("post-reset create");
    if (g_tex_created != 2) return fail("sink not preserved across reset");
    /* defaults re-applied */
    float cc[4];
    efx_render_clear_color(cc);
    if (cc[0] != 0.0f || cc[1] != 0.0f || cc[2] != 0.0f || cc[3] != 1.0f)
        return fail("clear color not reset");
    efx_render_shutdown();
    efx_render_install_sink(NULL);
    return 0;
}

/* sink-less texture creation is CPU-only: a live slot with the requested size
 * and no native object (ADR 0052). */
static int texture_sinkless(void) {
    uint8_t px[4] = {1, 2, 3, 4};
    uint64_t t1 = efx_render_texture_create(2, 3, px, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!t1 || !efx_render_texture_alive(t1)) return fail("sinkless create");
    int w = 0, h = 0;
    efx_render_texture_size(t1, &w, &h);
    if (w != 2 || h != 3) return fail("sinkless size");
    if (efx_render_texture_native(t1) != NULL) return fail("sinkless native");
    /* destroy without a sink is safe and leaves no native release pending */
    if (efx_render_texture_destroy(t1) != EFX_RENDER_OK)
        return fail("sinkless destroy");
    if (efx_render_texture_alive(t1)) return fail("sinkless alive after destroy");
    uint64_t t2 = efx_render_texture_create(1, 1, px, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!t2) return fail("sinkless recreate");
    efx_render_shutdown();
    return 0;
}

/* F6e: the mipmaps creation flag is stored on the slot and read back;
 * any truthy value normalizes to 1, absent/false to 0 */
static int texture_mipmaps(void) {    install_mock_sink();
    uint8_t px[16] = {0};
    uint64_t plain = efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT,
                                               EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    uint64_t mip = efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT,
                                             EFX_FILTER_LINEAR, 1, 0, EFX_TEX_FORMAT_RGBA8);
    uint64_t normalized = efx_render_texture_create(
        2, 2, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 7, 0, EFX_TEX_FORMAT_RGBA8);
    if (!plain || !mip || !normalized) return fail("texture create");
    int w = 0, f = 0, m = -1;
    efx_render_texture_sampler(plain, &w, &f, &m);
    if (m != 0) return fail("plain mipmaps flag");
    efx_render_texture_sampler(mip, &w, &f, &m);
    if (m != 1) return fail("mipmaps flag not set");
    efx_render_texture_sampler(normalized, &w, &f, &m);
    if (m != 1) return fail("mipmaps flag not normalized");
    efx_render_texture_destroy(plain);
    efx_render_texture_destroy(mip);
    efx_render_texture_destroy(normalized);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* dynamic textures: create-time opt-in, full-contents update, error surface */
static int texture_dynamic_update(void) {
    install_mock_sink();
    uint8_t px[4] = {1, 2, 3, 4};
    uint64_t dyn = efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT,
                                             EFX_FILTER_LINEAR, 0, 1, EFX_TEX_FORMAT_RGBA8);
    if (!dyn || efx_render_texture_dynamic(dyn) != 1)
        return fail("dynamic create/query");
    if (g_tex_created != 1) return fail("dynamic create did not reach sink");
    if (efx_render_texture_update(dyn, px) != EFX_RENDER_OK)
        return fail("dynamic update");
    if (g_tex_updated != 1) return fail("update did not reach sink");
    if (efx_render_texture_update(dyn, NULL) != EFX_RENDER_ERR_ARG)
        return fail("NULL pixels");
    /* non-dynamic textures reject updates; the flag normalizes */
    uint64_t plain = efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT,
                                               EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!plain || efx_render_texture_dynamic(plain) != 0)
        return fail("plain dynamic flag");
    if (efx_render_texture_update(plain, px) != EFX_RENDER_ERR_ARG)
        return fail("non-dynamic update accepted");
    /* dynamic and mipmaps are mutually exclusive */
    if (efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT,
                                  EFX_FILTER_LINEAR, 1, 1, EFX_TEX_FORMAT_RGBA8) != 0)
        return fail("dynamic + mipmaps accepted");
    /* bad handles */
    if (efx_render_texture_update(0, px) != EFX_RENDER_ERR_HANDLE)
        return fail("null handle");
    if (efx_render_texture_update(0xDEADBEEF, px) != EFX_RENDER_ERR_HANDLE)
        return fail("garbage handle");
    /* destroyed textures are dead */
    if (efx_render_texture_destroy(dyn) != EFX_RENDER_OK) return fail("destroy");
    if (efx_render_texture_update(dyn, px) != EFX_RENDER_ERR_HANDLE)
        return fail("update after destroy");
    efx_render_end_frame();
    efx_render_shutdown();
    efx_render_install_sink(NULL);
    return 0;
}

/* dynamic updates in a CPU-only run validate and succeed with no upload
 * (ADR 0052 seam, the video-precondition case) */
static int texture_dynamic_sinkless(void) {
    efx_render_install_sink(NULL);
    g_tex_updated = 0; /* counter persists across cases */
    uint8_t px[4] = {5, 6, 7, 8};
    uint64_t t = efx_render_texture_create(2, 3, px, EFX_TEX_WRAP_REPEAT,
                                           EFX_FILTER_LINEAR, 0, 1, EFX_TEX_FORMAT_RGBA8);
    if (!t || efx_render_texture_native(t) != NULL)
        return fail("sinkless dynamic create");
    if (efx_render_texture_dynamic(t) != 1) return fail("sinkless dynamic flag");
    if (efx_render_texture_update(t, px) != EFX_RENDER_OK)
        return fail("sinkless update");
    efx_texture_update_region r = {.x = 1, .y = 1, .src_x = 0, .src_y = 0,
                                   .w = 1, .h = 1, .src_w = 2, .src_h = 3};
    if (efx_render_texture_update_region(t, &r, px) != EFX_RENDER_OK)
        return fail("sinkless region update");
    if (g_tex_updated != 0) return fail("sinkless update reached sink");
    efx_render_shutdown();
    return 0;
}

/* region updates: descriptor forwarding, source crops, bounds, and format */
static int texture_region_update(void) {
    install_mock_sink();
    uint8_t px[16] = {0};
    uint64_t dyn = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT,
                                             EFX_FILTER_LINEAR, 0, 1,
                                             EFX_TEX_FORMAT_RGBA8);
    if (!dyn) return fail("region dynamic create");
    if (efx_render_texture_update(dyn, px) != EFX_RENDER_OK)
        return fail("region full update");
    if (g_tex_updated != 1 ||
        g_last_update_region.x != 0 || g_last_update_region.y != 0 ||
        g_last_update_region.src_x != 0 || g_last_update_region.src_y != 0 ||
        g_last_update_region.w != 4 || g_last_update_region.h != 4 ||
        g_last_update_region.src_w != 4 || g_last_update_region.src_h != 4 ||
        g_last_update_format != EFX_TEX_FORMAT_RGBA8)
        return fail("full update region descriptor");
    efx_texture_update_region r = {.x = 1, .y = 2, .src_x = 1, .src_y = 0,
                                   .w = 2, .h = 1, .src_w = 4, .src_h = 4};
    if (efx_render_texture_update_region(dyn, &r, px) != EFX_RENDER_OK)
        return fail("region update");
    if (g_tex_updated != 2 ||
        g_last_update_region.x != 1 || g_last_update_region.y != 2 ||
        g_last_update_region.src_x != 1 || g_last_update_region.src_y != 0 ||
        g_last_update_region.w != 2 || g_last_update_region.h != 1 ||
        g_last_update_region.src_w != 4 || g_last_update_region.src_h != 4)
        return fail("region descriptor forwarding");
    /* invalid geometry / arguments are rejected before the sink */
    int before = g_tex_updated;
    efx_texture_update_region bad = r;
    bad.w = 0;
    if (efx_render_texture_update_region(dyn, &bad, px) != EFX_RENDER_ERR_ARG)
        return fail("zero width accepted");
    bad = r;
    bad.x = 3;
    if (efx_render_texture_update_region(dyn, &bad, px) != EFX_RENDER_ERR_ARG)
        return fail("destination overflow accepted");
    bad = r;
    bad.src_y = 4;
    if (efx_render_texture_update_region(dyn, &bad, px) != EFX_RENDER_ERR_ARG)
        return fail("source overflow accepted");
    bad = r;
    bad.src_x = -1;
    if (efx_render_texture_update_region(dyn, &bad, px) != EFX_RENDER_ERR_ARG)
        return fail("negative source accepted");
    if (efx_render_texture_update_region(dyn, NULL, px) != EFX_RENDER_ERR_ARG)
        return fail("NULL region accepted");
    if (efx_render_texture_update_region(dyn, &r, NULL) != EFX_RENDER_ERR_ARG)
        return fail("NULL pixels accepted");
    if (g_tex_updated != before)
        return fail("invalid region reached sink");
    uint64_t plain = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT,
                                               EFX_FILTER_LINEAR, 0, 0,
                                               EFX_TEX_FORMAT_RGBA8);
    if (!plain ||
        efx_render_texture_update_region(plain, &r, px) != EFX_RENDER_ERR_ARG)
        return fail("non-dynamic region update accepted");
    if (efx_render_texture_update_region(0, &r, px) != EFX_RENDER_ERR_HANDLE)
        return fail("bad handle region update");
    /* indexed format reaches the sink through the region hook */
    uint8_t idx[16] = {0};
    uint64_t idyn = efx_render_texture_create(4, 4, idx, EFX_TEX_WRAP_REPEAT,
                                              EFX_FILTER_NEAREST, 0, 1,
                                              EFX_TEX_FORMAT_INDEXED8);
    if (!idyn ||
        efx_render_texture_update_region(idyn, &r, idx) != EFX_RENDER_OK)
        return fail("indexed region update");
    if (g_last_update_format != EFX_TEX_FORMAT_INDEXED8)
        return fail("indexed region format");
    efx_render_texture_destroy(dyn);
    efx_render_texture_destroy(plain);
    efx_render_texture_destroy(idyn);
    efx_render_end_frame();
    efx_render_shutdown();
    efx_render_install_sink(NULL);
    return 0;
}

/* updating a retained (bind_refs > 0, release_pending) texture touches only
 * bytes — slot state, retention, and deferred release are untouched (ADR 0027
 * + live binding semantics) */
static int texture_dynamic_retained(void) {
    static const uint8_t px[4] = {255, 255, 255, 255};
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t idx[3] = {0, 1, 2};

    install_mock_sink();
    uint64_t tex = efx_render_texture_create(1, 1, px, EFX_TEX_WRAP_REPEAT,
                                             EFX_FILTER_LINEAR, 0, 1, EFX_TEX_FORMAT_RGBA8);
    if (!tex) return fail("create");
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9; s.positions = pos;
    s.indices_len = 3; s.indices = idx;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("fixture");
    efx_material m;
    efx_material_default(&m);
    m.diffuse_map = tex;
    efx_meshdata_set_material(md, 0, &m, 1);
    uint64_t h = efx_render_mesh_create(md);
    if (!h) return fail("mesh create");
    efx_meshdata_destroy(md);

    /* update while retained (bind_refs > 0, alive): only bytes change, slot
     * state and retention are untouched */
    if (efx_render_texture_update(tex, px) != EFX_RENDER_OK)
        return fail("update while retained");
    if (g_tex_updated != 1) return fail("retained update did not reach sink");

    /* destroy while bound: release pending, native retained, core dead */
    if (efx_render_texture_destroy(tex) != EFX_RENDER_OK)
        return fail("destroy while bound");
    if (efx_render_texture_native(tex) == NULL) return fail("native released");
    if (g_tex_destroyed != 0) return fail("release not deferred");
    if (efx_render_texture_update(tex, px) != EFX_RENDER_ERR_HANDLE)
        return fail("update after destroy");

    efx_material plain;
    efx_material_default(&plain);
    if (efx_render_mesh_set_material(h, 0, &plain, 1) != EFX_RENDER_OK)
        return fail("rebind");
    efx_render_mesh_destroy(h);
    efx_render_end_frame();
    if (g_tex_destroyed != 1) return fail("deferred release after unbind");
    if (efx_render_texture_update(tex, px) != EFX_RENDER_ERR_HANDLE)
        return fail("update after release");
    efx_render_shutdown();
    return 0;
}

static int record_fields(void) {
    install_mock_sink();
    uint8_t px[4] = {0, 0, 255, 255};
    uint64_t tex = efx_render_texture_create(64, 32, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    float color[4] = {1, 0.5, 0.25, 0.125};
    float src[4] = {8, 4, 16, 8};
    efx_render_quad(1, 2, 30, 40, tex, color, 45, 2, src, 1, 15, 20, EFX_BLEND_INHERIT, 0);
    int count = 0;
    const efx_record *r = efx_render_records(&count);
    if (count != 1) return fail("count");
    if (r[0].type != EFX_RECORD_QUAD) return fail("record type");
    if (r[0].u.quad.tw != 64 || r[0].u.quad.th != 32) return fail("texel size");
    if (!feq(r[0].u.quad.sx, 8) || !feq(r[0].u.quad.sw, 16) ||
        !feq(r[0].u.quad.sh, 8))
        return fail("source rect");
    if (!feq(r[0].u.quad.color[1], 0.5f) || !feq(r[0].u.quad.color[3], 0.125f))
        return fail("tint");
    /* default source rect = full texture */
    efx_render_quad(0, 0, 4, 4, tex, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    r = efx_render_records(&count);
    if (!feq(r[1].u.quad.sw, 64) || !feq(r[1].u.quad.sh, 32))
        return fail("default src");
    /* default tint = opaque white */
    if (!feq(r[1].u.quad.color[0], 1) || !feq(r[1].u.quad.color[3], 1))
        return fail("default tint");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int batching(void) {
    install_mock_sink();
    uint8_t px[4] = {255, 255, 255, 255};
    uint64_t t1 = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    uint64_t t2 = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    /* sequence: A A B A  -> three runs (t1x2, t2, t1) */
    efx_render_quad(0, 0, 4, 4, t1, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    efx_render_quad(5, 0, 4, 4, t1, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    efx_render_set_blend(EFX_BLEND_ADDITIVE);
    efx_render_quad(9, 0, 4, 4, t1, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    efx_render_quad(12, 0, 4, 4, t2, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    efx_render_set_blend(EFX_BLEND_ALPHA);
    efx_render_quad(15, 0, 4, 4, t1, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    int run_count = 0;
    const efx_draw_run *runs = efx_render_runs(&run_count);
    if (run_count != 4) return fail("expected 4 runs");
    if (runs[0].texture != t1 || runs[0].count != 2) return fail("run 0");
    if (runs[1].blend != EFX_BLEND_ADDITIVE) return fail("run 1 blend");
    if (runs[2].texture != t2) return fail("run 2 texture");
    if (runs[3].texture != t1 || runs[3].start != 4) return fail("run 3");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int meshdata_validation(void) {
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t idx[3] = {0, 1, 2};
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9;
    s.positions = pos;
    s.indices_len = 3;
    s.indices = idx;

    int err = -1;
    /* indexed: vertex count need not be divisible by 3 */
    s.indices = idx;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("valid indexed surface rejected");
    efx_meshdata_destroy(md);
    /* (idempotency is supplied by the JS wrapper's alive flag, as with
        ImageData; the core release is call-once) */

    /* non-indexed: vertex count must be divisible by 3 (2 verts is not) */
    s.indices_len = 0;
    s.indices = NULL;
    s.positions_len = 6;
    if (efx_meshdata_create(&s, 1, &err)) return fail("non-multiple vcount ok?");
    if (err != EFX_MESHERR_LEN) return fail("wrong error for vcount");
    s.positions_len = 9;

    /* index out of vertex range */
    uint32_t bad_idx[3] = {0, 3, 1};
    s.indices_len = 3;
    s.indices = bad_idx;
    if (efx_meshdata_create(&s, 1, &err)) return fail("oob index ok?");
    if (err != EFX_MESHERR_INDEX) return fail("wrong error for index");

    /* positions length not a multiple of 3 */
    s.indices_len = 0;
    s.indices = NULL;
    s.positions_len = 7;
    if (efx_meshdata_create(&s, 1, &err)) return fail("bad pos len ok?");
    if (err != EFX_MESHERR_LEN) return fail("wrong error for pos len");

    /* attribute mismatch: normals shorter than positions */
    static const float nrm[6] = {0, 0, 1, 0, 0, 1};
    s.positions_len = 9;
    s.normals_len = 6;
    s.normals = nrm;
    if (efx_meshdata_create(&s, 1, &err)) return fail("normals mismatch ok?");
    if (err != EFX_MESHERR_LEN) return fail("wrong error for normals");

    /* surface count cap: 17 surfaces rejected, 16 accepted */
    s.normals_len = 0;
    s.normals = NULL;
    efx_surface_src many[EFX_MESH_MAX_SURFACES + 1];
    for (int i = 0; i <= EFX_MESH_MAX_SURFACES; i++) {
        many[i] = s;
    }
    if (efx_meshdata_create(many, EFX_MESH_MAX_SURFACES + 1, &err))
        return fail("17 surfaces ok?");
    if (err != EFX_MESHERR_COUNT) return fail("wrong error for count");
    md = efx_meshdata_create(many, EFX_MESH_MAX_SURFACES, &err);
    if (!md) return fail("16 surfaces rejected");
    if (md->surface_count != EFX_MESH_MAX_SURFACES) return fail("surface count");
    efx_meshdata_destroy(md);

    /* deep copy: mutating the source does not affect the mesh data */
    s.positions_len = 9;
    float pos2[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    s.positions = pos2;
    md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("copy fixture");
    pos2[0] = 99.0f;
    if (!feq(md->surfaces[0].positions[0], 0.0f)) return fail("not deep-copied");
    efx_meshdata_destroy(md);
    return 0;
}

/* F6c: joints/weights are a paired, four-influences-per-vertex attribute */
static int meshdata_skinning(void) {
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t joints[12] = {0, 1, 2, 3, 0, 0, 0, 0, 1, 1, 1, 1};
    float weights[12] = {1, 0, 0, 0, 0.5f, 0.5f, 0, 0, 1, 0, 0, 0};
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9;
    s.positions = pos;

    int err = -1;
    /* unpaired: joints without weights is rejected */
    s.joints_len = 12;
    s.joints = joints;
    if (efx_meshdata_create(&s, 1, &err)) return fail("unpaired joints ok?");
    if (err != EFX_MESHERR_LEN) return fail("wrong error for unpaired");

    /* unpaired: weights without joints is rejected */
    s.joints_len = 0;
    s.joints = NULL;
    s.weights_len = 12;
    s.weights = weights;
    if (efx_meshdata_create(&s, 1, &err)) return fail("unpaired weights ok?");
    if (err != EFX_MESHERR_LEN) return fail("wrong error for unpaired w");

    /* valid pair: retained and deep-copied */
    s.joints_len = 12;
    s.joints = joints;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("valid skinned surface rejected");
    if (!md->surfaces[0].joints || !md->surfaces[0].weights)
        return fail("skinned attributes not retained");
    if (md->surfaces[0].joints[1] != 1) return fail("joint value");
    if (!feq(md->surfaces[0].weights[4], 0.5f)) return fail("weight value");
    joints[0] = 99;
    weights[0] = 99.0f;
    if (md->surfaces[0].joints[0] != 0 || !feq(md->surfaces[0].weights[0], 1.0f))
        return fail("skinned attributes not deep-copied");
    efx_meshdata_destroy(md);

    /* count mismatch: joints shorter than vertexCount*4 */
    s.joints_len = 8;
    if (efx_meshdata_create(&s, 1, &err)) return fail("short joints ok?");
    if (err != EFX_MESHERR_LEN) return fail("wrong error for short joints");

    /* count mismatch: weights shorter than vertexCount*4 */
    s.joints_len = 12;
    s.weights_len = 4;
    if (efx_meshdata_create(&s, 1, &err)) return fail("short weights ok?");
    if (err != EFX_MESHERR_LEN) return fail("wrong error for short weights");
    return 0;
}

static int mesh_lifecycle(void) {
    install_mock_sink();
    efx_meshdata *md = make_two_surface_mesh();
    if (!md) return fail("fixture");
    uint64_t m1 = efx_render_mesh_create(md);
    if (!m1 || !efx_render_mesh_alive(m1)) return fail("mesh create");
    if (!efx_render_mesh_surface_count(m1)) {
        if (efx_render_mesh_surface_count(m1) != 2) return fail("surface count");
    }
    /* uploaded straight to the mock sink: 2 surfaces, 3+3 verts */
    if (g_mesh_created != 1) return fail("sink create_mesh not called");
    if (g_last_mesh_surf_count != 2) return fail("gpu surface count");
    if (g_last_mesh_vert_total != 6) return fail("gpu vertex total");
    /* surface 0: 3 real indices; surface 1: 3 synthesized identity ones */
    if (g_last_mesh_index_total != 6) return fail("gpu index total");

    /* Mesh is a copy: destroying the MeshData keeps the Mesh alive */
    efx_meshdata_destroy(md);
    if (!efx_render_mesh_alive(m1)) return fail("mesh depends on meshdata");

    /* alive drops immediately (JS wrapper owns the documented idempotency);
       the native release defers to frame end */
    if (efx_render_mesh_destroy(m1) != EFX_RENDER_OK) return fail("mesh destroy");
    if (efx_render_mesh_alive(m1)) return fail("alive after destroy");
    if (g_mesh_destroyed != 0) return fail("destroy not deferred");
    efx_render_end_frame();
    if (g_mesh_destroyed != 1) return fail("deferred mesh destroy");
    if (efx_render_mesh_alive(m1)) return fail("alive after destroy");
    if (efx_render_mesh_destroy(m1) == EFX_RENDER_OK)
        return fail("dead mesh handle destroy");

    /* the released slot is reused (same index, bumped generation) and the
       stale handle stays dead */
    uint64_t stale = m1;
    md = make_two_surface_mesh();
    uint64_t m2 = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m2 || m2 == stale) return fail("mesh handle reuse");
    if ((m2 & 0xffffffffu) != (stale & 0xffffffffu)) return fail("mesh slot not reused");
    if (efx_render_mesh_alive(stale)) return fail("stale mesh alive");
    if (!efx_render_mesh_alive(m2)) return fail("reused slot not alive");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int mesh_sinkless(void) {
    /* no sink: the mesh is CPU-only (native NULL) but retains its interleaved
       CPU geometry; a later sink install does not upload it (ADR 0052) */
    g_tex_created = g_mesh_created = 0;
    uint8_t px[4] = {255, 0, 0, 255};
    uint64_t t = efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    (void)t;
    if (g_tex_created != 0) return fail("texture created without sink");
    efx_meshdata *md = make_two_surface_mesh();
    if (!md) return fail("fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("sinkless mesh create");
    if (g_mesh_created != 0) return fail("mesh created without sink");
    static const efx_render_sink sink = {
        NULL, mock_create, mock_destroy, mock_update, mock_create_mesh,
        mock_destroy_mesh, NULL, mock_create_rt, mock_destroy_rt,
    };
    efx_render_install_sink(&sink);
    if (g_mesh_created != 0) return fail("mesh uploaded after late sink");
    if (efx_render_mesh_destroy(m) != EFX_RENDER_OK) return fail("destroy");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* material-alpha-modes: the transparent-pass route is snapshotted into the
   mesh record at record time and survives a later rebind */
static int alpha_route_snapshot(void) {
    install_mock_sink();
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("mesh create");

    /* surface 0 bound blend, surface 1 left default (opaque) */
    efx_material bm;
    efx_material_default(&bm);
    bm.alpha_mode = EFX_ALPHA_BLEND;
    if (efx_render_mesh_set_material(m, 0, &bm, 1) != EFX_RENDER_OK)
        return fail("set blend material");
    efx_render_begin_frame();
    if (efx_render_mesh(m, NULL, NULL, 0, 1, 0) != EFX_RENDER_OK)
        return fail("record");
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 1 || recs[0].type != EFX_RECORD_MESH) return fail("record");
    const efx_mesh_record *mr = &recs[0].u.mesh;
    if (mr->surface_alpha[0] != EFX_ALPHA_BLEND)
        return fail("surface 0 route not blend");
    if (mr->surface_alpha[1] != EFX_ALPHA_OPAQUE)
        return fail("surface 1 route not opaque");

    /* a rebind after record time must not change the snapshotted route */
    efx_material om;
    efx_material_default(&om);
    if (efx_render_mesh_set_material(m, 0, &om, 1) != EFX_RENDER_OK)
        return fail("rebind opaque");
    if (mr->surface_alpha[0] != EFX_ALPHA_BLEND)
        return fail("route changed after rebind");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int mesh_record_fields(void) {
    install_mock_sink();
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("mesh create");

    float transform[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 2, 3, 4, 1};
    float tint[4] = {1, 0.5, 0.25, 1};
    efx_camera3d cam;
    memset(&cam, 0, sizeof(cam));
    cam.pos[0] = 0;
    cam.pos[1] = 2;
    cam.pos[2] = 5;
    cam.target[0] = 0;
    cam.target[1] = 0;
    cam.target[2] = 0;
    cam.fov = 60;
    cam.near_z = 0.1f;
    cam.far_z = 100.0f;
    efx_render_set_camera3d(&cam);
    efx_render_mesh(m, transform, tint, 0, 1, 0);
    /* value snapshot: a later camera change must not apply */
    efx_camera3d cam2;
    memset(&cam2, 0, sizeof(cam2));
    cam2.pos[2] = 50;
    cam2.fov = 30;
    efx_render_set_camera3d(&cam2);
    /* dead mesh handle rejected */
    if (efx_render_mesh(0, NULL, NULL, 0, 1, 0) != EFX_RENDER_ERR_HANDLE)
        return fail("null mesh accepted");

    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 1) return fail("record count");
    const efx_mesh_record *mr = &recs[0].u.mesh;
    if (recs[0].type != EFX_RECORD_MESH) return fail("record type");
    if (mr->mesh != m) return fail("mesh handle");
    if (!feq(mr->transform[12], 2) || !feq(mr->transform[13], 3) ||
        !feq(mr->transform[14], 4))
        return fail("transform column-major storage");
    if (!feq(mr->color[1], 0.5f)) return fail("tint");
    /* camera snapshotted at record time */
    if (!feq(mr->camera.pos[2], 5) || !feq(mr->camera.fov, 60))
        return fail("camera snapshot");
    if (!feq(mr->camera.near_z, 0.1f) || !feq(mr->camera.far_z, 100.0f))
        return fail("camera depth range");

    /* default transform = identity, default tint = white */
    if (efx_render_mesh(m, NULL, NULL, 0, 1, 0) != EFX_RENDER_OK)
        return fail("default args rejected");
    recs = efx_render_records(&count);
    mr = &recs[1].u.mesh;
    if (!feq(mr->transform[0], 1) || !feq(mr->transform[5], 1) ||
        !feq(mr->transform[10], 1) || !feq(mr->transform[15], 1))
        return fail("default identity");
    if (!feq(mr->transform[12], 0)) return fail("identity translation");
    if (!feq(mr->color[0], 1) || !feq(mr->color[3], 1)) return fail("white tint");
    /* second record saw the NEW camera (value snapshot both ways) */
    if (!feq(mr->camera.pos[2], 50) || !feq(mr->camera.fov, 30))
        return fail("new camera on later record");
    /* blend value-snapshots into mesh records too */
    efx_render_set_blend(EFX_BLEND_ADDITIVE);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    recs = efx_render_records(&count);
    if (recs[2].u.mesh.blend != EFX_BLEND_ADDITIVE) return fail("mesh blend");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int blend_overrides(void) {
    install_mock_sink();
    uint8_t px[4] = {255, 255, 255, 255};
    uint64_t tex = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT,
                                             EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    /* frame reset: a mode set before begin_frame is wiped to alpha */
    efx_render_set_blend(EFX_BLEND_ADDITIVE);
    efx_render_begin_frame();
    efx_render_quad(0, 0, 4, 4, tex, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    /* per-draw override wins over the frame state */
    efx_render_quad(0, 0, 4, 4, tex, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_SUBTRACTIVE, 0);
    /* billboard override */
    efx_camera3d cam = {{0, 2, 5}, {0, 0, 0}, 60, 0.1f, 100};
    efx_render_set_camera3d(&cam);
    float pos[3] = {0, 0, 0};
    efx_render_billboard(tex, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1, NULL,
                         0, EFX_BLEND_ADDITIVE, 0);

    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 3) return fail("blend record count");
    if (recs[0].u.quad.blend != EFX_BLEND_ALPHA) return fail("frame reset");
    if (recs[1].u.quad.blend != EFX_BLEND_SUBTRACTIVE) return fail("quad override");
    if (recs[2].u.billboard.blend != EFX_BLEND_ADDITIVE)
        return fail("billboard override");

    /* mesh: surface 0 material override, surface 1 inherits the frame state */
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    efx_material mat;
    efx_material_default(&mat);
    mat.blend = EFX_BLEND_ADDITIVE;
    efx_render_mesh_set_material(m, 0, &mat, 1);
    efx_render_set_blend(EFX_BLEND_SUBTRACTIVE);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    recs = efx_render_records(&count);
    const efx_mesh_record *mr = &recs[count - 1].u.mesh;
    if (mr->surface_blend[0] != EFX_BLEND_ADDITIVE)
        return fail("mesh material blend");
    if (mr->surface_blend[1] != EFX_BLEND_SUBTRACTIVE)
        return fail("mesh inherited blend");

    /* particles: configured blend wins; unset inherits the frame state */
    efx_particle_config pc;
    memset(&pc, 0, sizeof(pc));
    pc.texture = tex;
    pc.max = 8;
    pc.space = EFX_SPACE_WORLD;
    pc.facing = EFX_FACING_VIEW;
    pc.blend = EFX_BLEND_INHERIT;
    pc.life_min = 1;
    pc.life_max = 1;
    pc.emitter_lifetime = -1;
    pc.speed_scale = 1;
    pc.size_count = 1;
    pc.sizes[0] = 1;
    pc.color_count = 1;
    pc.colors[0][0] = pc.colors[0][1] = pc.colors[0][2] = pc.colors[0][3] = 1;
    int err = 0;
    uint64_t ps = efx_render_particles_create(&pc, &err);
    if (!ps) return fail("particle create");
    efx_render_set_blend(EFX_BLEND_ADDITIVE);
    efx_render_particles_draw(ps);
    recs = efx_render_records(&count);
    if (recs[count - 1].u.particles.blend != EFX_BLEND_ADDITIVE)
        return fail("particle inherit");
    pc.blend = EFX_BLEND_SUBTRACTIVE;
    efx_render_particles_set(ps, &pc);
    efx_render_particles_draw(ps);
    recs = efx_render_records(&count);
    if (recs[count - 1].u.particles.blend != EFX_BLEND_SUBTRACTIVE)
        return fail("particle configured");
    efx_render_particles_destroy(ps);

    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int mesh_record_order(void) {    install_mock_sink();
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    uint8_t px[4] = {255, 255, 255, 255};
    uint64_t t = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    /* quads A A, mesh, quad B: quad runs must not span the mesh record */
    efx_render_quad(0, 0, 4, 4, t, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    efx_render_quad(5, 0, 4, 4, t, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_quad(9, 0, 4, 4, t, NULL, 0, 1, NULL, 0, 2, 2, EFX_BLEND_INHERIT, 0);
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 4) return fail("record count");
    if (recs[0].type != EFX_RECORD_QUAD || recs[1].type != EFX_RECORD_QUAD ||
        recs[2].type != EFX_RECORD_MESH || recs[3].type != EFX_RECORD_QUAD)
        return fail("order");
    if (recs[2].sort_key != 2) return fail("mesh sort key");
    int run_count = 0;
    const efx_draw_run *runs = efx_render_runs(&run_count);
    if (run_count != 2) return fail("mesh must break quad runs");
    if (runs[0].start != 0 || runs[0].count != 2) return fail("run before mesh");
    if (runs[1].start != 3 || runs[1].count != 1) return fail("run after mesh");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* B1: a 3D record between 2D records must not change the texture handles the
 * 2D records sample. The font atlas is just a texture here; the assertion is
 * that the handle recorded before and after a mesh is identical and the run
 * split at the mesh keeps both halves independent. */
static int mesh_record_texture_identity(void) {
    install_mock_sink();
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t mesh = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!mesh) return fail("interleaved mesh fixture");
    uint8_t px[4] = {255, 255, 255, 255};
    uint64_t atlas = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_CLAMP,
                                               EFX_FILTER_NEAREST, 0, 0, EFX_TEX_FORMAT_RGBA8);
    uint64_t other = efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_REPEAT,
                                               EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!atlas || !other) return fail("interleaved texture fixture");
    efx_render_quad(0, 0, 4, 4, atlas, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    efx_render_mesh(mesh, NULL, NULL, 0, 1, 0);
    efx_render_quad(4, 0, 4, 4, atlas, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    efx_render_quad(8, 0, 4, 4, other, NULL, 0, 1, NULL, 0, 1, 1,
                    EFX_BLEND_INHERIT, 0);
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 4) return fail("interleaved record count");
    if (recs[0].type != EFX_RECORD_QUAD ||
        recs[1].type != EFX_RECORD_MESH ||
        recs[2].type != EFX_RECORD_QUAD ||
        recs[3].type != EFX_RECORD_QUAD)
        return fail("interleaved record order");
    if (recs[0].u.quad.texture != atlas || recs[2].u.quad.texture != atlas)
        return fail("atlas handle changed across mesh");
    if (recs[3].u.quad.texture != other)
        return fail("later texture handle changed");
    int run_count = 0;
    const efx_draw_run *runs = efx_render_runs(&run_count);
    if (run_count != 3) return fail("interleaved run count");
    if (runs[0].start != 0 || runs[0].count != 1 ||
        runs[0].texture != atlas)
        return fail("run before mesh");
    if (runs[1].start != 2 || runs[1].count != 1 ||
        runs[1].texture != atlas)
        return fail("run after mesh");
    if (runs[2].start != 3 || runs[2].count != 1 ||
        runs[2].texture != other)
        return fail("run after texture switch");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int mesh_record_budget(void) {
    install_mock_sink();
    /* one 16-surface mesh records as ONE record (budget counts records,
       playback expands per surface — design Risks) */
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t idx[3] = {0, 1, 2};
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9;
    s.positions = pos;
    s.indices_len = 3;
    s.indices = idx;
    efx_surface_src many[EFX_MESH_MAX_SURFACES];
    for (int i = 0; i < EFX_MESH_MAX_SURFACES; i++) {
        many[i] = s;
    }
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(many, EFX_MESH_MAX_SURFACES, &err);
    if (!md) return fail("16-surface fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("16-surface mesh create");
    if (efx_render_mesh(m, NULL, NULL, 0, 1, 0) != EFX_RENDER_OK)
        return fail("16-surface mesh record");
    int count = 0;
    efx_render_records(&count);
    if (count != 1) return fail("16-surface mesh must be one record");
    /* and the budget still trips eventually on mesh records */
    int pushed = 0;
    for (;;) {
        int rc = efx_render_mesh(m, NULL, NULL, 0, 1, 0);
        if (rc == EFX_RENDER_ERR_BUDGET) break;
        if (rc != EFX_RENDER_OK) return fail("mesh budget loop error");
        pushed++;
        if (pushed > 1000000) return fail("mesh budget never reached");
    }
    size_t max_records = EFX_RENDER_RECORD_BUDGET_BYTES / sizeof(efx_record);
    if ((size_t)pushed + 1 != max_records)
        return fail("mesh budget capacity mismatch");
    efx_render_begin_frame();
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* mesh bounds (mesh frustum culling, ADR 0065): computed at ingest from all
   surfaces' positions, replaced verbatim by the override, carried onto the
   mesh slot */
static int meshdata_bounds(void) {
    static const float pos0[9] = {0, 0, 0, 2, 0, 0, 0, 2, 0};
    static const float pos1[9] = {-1, 0, 5, 3, 0, 5, -1, 4, 5};
    efx_surface_src src[2];
    memset(src, 0, sizeof(src));
    src[0].positions_len = 9;
    src[0].positions = pos0;
    src[1].positions_len = 9;
    src[1].positions = pos1;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(src, 2, &err);
    if (!md) return fail("fixture");
    if (!feq(md->bounds_min[0], -1) || !feq(md->bounds_min[1], 0) ||
        !feq(md->bounds_min[2], 0)) return fail("computed bounds min");
    if (!feq(md->bounds_max[0], 3) || !feq(md->bounds_max[1], 4) ||
        !feq(md->bounds_max[2], 5)) return fail("computed bounds max");

    /* override: stored verbatim (an inverted box is the caller's statement) */
    float omin[3] = {-9, -9, -9}, omax[3] = {9, 9, 1};
    efx_meshdata_set_bounds(md, omin, omax);
    if (!feq(md->bounds_min[0], -9) || !feq(md->bounds_max[2], 1))
        return fail("override bounds");

    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("mesh create");
    float gmin[3], gmax[3];
    if (!efx_render_mesh_bounds(m, gmin, gmax)) return fail("mesh bounds query");
    if (!feq(gmin[0], -9) || !feq(gmax[0], 9) || !feq(gmax[2], 1))
        return fail("bounds not carried to mesh");
    if (efx_render_mesh_bounds(0, gmin, gmax)) return fail("dead handle bounds");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* one-triangle mesh fixture (bounds 0..1 on x/y, z = 0) */
static efx_meshdata *make_origin_tri_md(void) {
    static const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    static const uint32_t idx[3] = {0, 1, 2};
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9;
    s.positions = pos;
    s.indices_len = 3;
    s.indices = idx;
    int err = 0;
    return efx_meshdata_create(&s, 1, &err);
}

static uint64_t make_origin_tri_mesh(void) {
    efx_meshdata *md = make_origin_tri_md();
    if (!md) return 0;
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    return m;
}

static void cull_camera(void) {
    /* eye on +z looking at the origin, fov 60, surface 640x480
       (aspect 4/3): half-height 5.77 and half-width 7.70 at the z=0 plane */
    efx_camera3d cam;
    memset(&cam, 0, sizeof(cam));
    cam.pos[2] = 10.0f;
    cam.fov = 60.0f;
    cam.near_z = 0.1f;
    cam.far_z = 100.0f;
    efx_render_set_camera3d(&cam);
    efx_render_set_viewport(640, 480);
}

static int mesh_frustum_cull(void) {
    install_mock_sink();
    cull_camera();
    uint64_t m = make_origin_tri_mesh();
    if (!m) return fail("fixture");

    float t_in[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float t_back[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 50, 1};
    float t_right_out[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 9, 0, 0, 1};
    float t_right_straddle[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 7, 0, 0, 1};
    int count = 0;

    /* inside: recorded */
    efx_render_begin_frame();
    if (efx_render_mesh(m, t_in, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("inside record");
    efx_render_records(&count);
    if (count != 1) return fail("inside mesh was culled");

    /* fully behind the camera plane: culled — no record, no error */
    efx_render_begin_frame();
    if (efx_render_mesh(m, t_back, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("culled draw must not error");
    efx_render_records(&count);
    if (count != 0) return fail("behind-camera mesh not culled");

    /* fully beyond the right plane: culled */
    efx_render_begin_frame();
    efx_render_mesh(m, t_right_out, NULL, 0, 1, 1);
    efx_render_records(&count);
    if (count != 0) return fail("off-frustum mesh not culled");

    /* straddling the right plane: always recorded (conservative) */
    efx_render_begin_frame();
    if (efx_render_mesh(m, t_right_straddle, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("straddle record");
    efx_render_records(&count);
    if (count != 1) return fail("straddling mesh was culled");

    /* cull disabled: the same outside draw records */
    efx_render_begin_frame();
    if (efx_render_mesh(m, t_right_out, NULL, 0, 1, 0) != EFX_RENDER_OK)
        return fail("cull=0 record");
    efx_render_records(&count);
    if (count != 1) return fail("cull=0 outside mesh was dropped");

    /* identity default transform (NULL) draws at the origin: recorded */
    efx_render_begin_frame();
    if (efx_render_mesh(m, NULL, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("NULL transform record");
    efx_render_records(&count);
    if (count != 1) return fail("NULL transform mesh culled");

    /* fail open: degenerate camera (eye == target) keeps the draw */
    efx_camera3d deg;
    memset(&deg, 0, sizeof(deg));
    deg.pos[0] = deg.pos[1] = deg.pos[2] = 5.0f;
    deg.target[0] = 5.0f;
    deg.target[1] = 5.0f;
    deg.target[2] = 5.0f;
    deg.fov = 60.0f;
    deg.near_z = 0.1f;
    deg.far_z = 100.0f;
    efx_render_set_camera3d(&deg);
    efx_render_begin_frame();
    if (efx_render_mesh(m, t_right_out, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("degenerate camera record");
    efx_render_records(&count);
    if (count != 1) return fail("degenerate camera culled the draw");

    /* fail open: inverted override bounds (min > max) keep the draw */
    cull_camera();
    float imin[3] = {5, 0, 0}, imax[3] = {-5, 0, 0};
    efx_meshdata *md = make_origin_tri_md();
    if (!md) return fail("fixture 2");
    efx_meshdata_set_bounds(md, imin, imax);
    uint64_t m2 = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m2) return fail("mesh create 2");
    efx_render_begin_frame();
    if (efx_render_mesh(m2, t_right_out, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("inverted bounds record");
    efx_render_records(&count);
    if (count != 1) return fail("inverted bounds culled the draw");

    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* culled draws consume no display-list budget: off-screen draws leave the
   record list empty and an in-view draw still records after them */
static int mesh_cull_budget(void) {
    install_mock_sink();
    cull_camera();
    uint64_t m = make_origin_tri_mesh();
    if (!m) return fail("fixture");
    float t_back[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 50, 1};
    float t_in[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    efx_render_begin_frame();
    for (int i = 0; i < 10000; i++) {
        if (efx_render_mesh(m, t_back, NULL, 0, 1, 1) != EFX_RENDER_OK)
            return fail("culled draw hit the budget");
    }
    if (efx_render_mesh(m, t_in, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("in-view draw after culled draws");
    int count = 0;
    efx_render_records(&count);
    if (count != 1) return fail("culled draws consumed budget");
    efx_render_begin_frame();
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* skinned draws are never frustum-culled (bind-pose bounds do not describe
   posed geometry): a rig mesh drawn posed at a transform fully outside its
   bind-pose bounds still records */
static int mesh_cull_skinned(void) {
    install_mock_sink();
    cull_camera();
    efx_meshdata *md = make_origin_tri_md();
    if (!md) return fail("fixture");
    /* minimal one-joint rig so skinned draws pass the rig gate */
    efx_rig *rig = calloc(1, sizeof(efx_rig));
    if (!rig) return fail("rig alloc");
    rig->joint_count = 1;
    rig->joint_nodes = malloc(sizeof(int));
    rig->joint_parents = malloc(sizeof(int));
    rig->inverse_bind = malloc(16 * sizeof(float));
    if (!rig->joint_nodes || !rig->joint_parents || !rig->inverse_bind)
        return fail("rig alloc");
    rig->joint_nodes[0] = 0;
    rig->joint_parents[0] = -1;
    for (int i = 0; i < 16; i++) {
        rig->inverse_bind[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    }
    efx_meshdata_set_rig(md, rig);
    uint64_t sm = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!sm) return fail("skinned mesh create");

    float t_out[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 9, 0, 0, 1};
    int count = 0;
    /* posed draw beyond the bind-pose box: recorded (bypass) */
    efx_render_begin_frame();
    if (efx_render_mesh(sm, t_out, NULL, 1, 1, 1) != EFX_RENDER_OK)
        return fail("skinned record");
    efx_render_records(&count);
    if (count != 1) return fail("skinned draw was culled");

    /* the same outside transform with skinned=0 uses bind bounds: culled */
    efx_render_begin_frame();
    if (efx_render_mesh(sm, t_out, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("bind draw");
    efx_render_records(&count);
    if (count != 0) return fail("bind-pose draw outside view not culled");

    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int lights_state(void) {
    install_mock_sink();
    efx_light_set ls;
    efx_render_lights(&ls);
    for (int i = 0; i < EFX_MAX_POINT_LIGHTS; i++) {
        if (ls.points[i].enabled) return fail("points default disabled");
    }
    if (ls.directional.enabled) return fail("directional default disabled");
    if (!feq(ls.ambient[0], 0) || !feq(ls.ambient[1], 0) ||
        !feq(ls.ambient[2], 0))
        return fail("scene ambient default black");

    float amb[4] = {0.2f, 0.3f, 0.4f, 1.0f};
    efx_render_set_ambient_light(amb);
    efx_render_lights(&ls);
    if (!feq(ls.ambient[0], 0.2f) || !feq(ls.ambient[1], 0.3f) ||
        !feq(ls.ambient[2], 0.4f))
        return fail("scene ambient set");
    efx_render_set_ambient_light(NULL);
    efx_render_lights(&ls);
    if (!feq(ls.ambient[0], 0) || !feq(ls.ambient[1], 0) ||
        !feq(ls.ambient[2], 0))
        return fail("scene ambient null disables");

    efx_point_light p;
    memset(&p, 0, sizeof(p));
    p.enabled = 1;
    p.pos[0] = 1; p.pos[1] = 2; p.pos[2] = 3;
    p.color[0] = 1; p.color[1] = 0.5f; p.color[2] = 0.25f; p.color[3] = 1;
    p.range = 10;
    efx_render_set_point_light(0, &p);
    efx_render_lights(&ls);
    if (!ls.points[0].enabled) return fail("slot 0 enabled");
    if (!feq(ls.points[0].pos[1], 2) || !feq(ls.points[0].range, 10))
        return fail("slot 0 values");
    if (ls.points[1].enabled) return fail("slot 1 untouched");

    /* replace only that slot */
    efx_point_light q = p;
    q.pos[0] = 9;
    efx_render_set_point_light(0, &q);
    efx_render_lights(&ls);
    if (!feq(ls.points[0].pos[0], 9)) return fail("slot replaced");

    /* null disables */
    efx_render_set_point_light(0, NULL);
    efx_render_lights(&ls);
    if (ls.points[0].enabled) return fail("null disables point");

    efx_dir_light dl;
    memset(&dl, 0, sizeof(dl));
    dl.enabled = 1;
    dl.dir[0] = 0; dl.dir[1] = -1; dl.dir[2] = 0;
    dl.color[0] = 0.2f; dl.color[1] = 0.3f; dl.color[2] = 0.4f; dl.color[3] = 1;
    efx_render_set_directional_light(&dl);
    efx_render_lights(&ls);
    if (!ls.directional.enabled || !feq(ls.directional.dir[1], -1))
        return fail("directional set");
    efx_render_set_directional_light(NULL);
    efx_render_lights(&ls);
    if (ls.directional.enabled) return fail("null disables directional");

    /* out-of-range slot ignored (binding raises RangeError before this) */
    efx_render_set_point_light(9, &p);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int light_snapshot(void) {
    install_mock_sink();
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t idx[3] = {0, 1, 2};
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9;
    s.positions = pos;
    s.indices_len = 3;
    s.indices = idx;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("mesh create");

    efx_point_light p;
    memset(&p, 0, sizeof(p));
    p.enabled = 1;
    p.pos[0] = 1; p.pos[1] = 1; p.pos[2] = 1;
    p.color[0] = 1; p.color[3] = 1;
    efx_render_set_point_light(0, &p);
    float amb[4] = {0.2f, 0.3f, 0.4f, 1.0f};
    efx_render_set_ambient_light(amb);
    if (efx_render_mesh(m, NULL, NULL, 0, 1, 0) != EFX_RENDER_OK)
        return fail("record");
    /* later light change must not alter the recorded snapshot */
    efx_render_set_point_light(0, NULL);
    float amb2[4] = {0.9f, 0.1f, 0.1f, 1.0f};
    efx_render_set_ambient_light(amb2);
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 1) return fail("record count");
    if (!recs[0].u.mesh.lights.points[0].enabled ||
        !feq(recs[0].u.mesh.lights.points[0].pos[0], 1))
        return fail("light snapshot in record");
    if (!feq(recs[0].u.mesh.lights.ambient[0], 0.2f) ||
        !feq(recs[0].u.mesh.lights.ambient[1], 0.3f) ||
        !feq(recs[0].u.mesh.lights.ambient[2], 0.4f))
        return fail("scene ambient snapshot in record");
    if (recs[0].u.mesh.lights.directional.enabled)
        return fail("directional snapshot default");
    efx_render_end_frame();
    efx_render_reset_state();
    efx_light_set ls;
    efx_render_lights(&ls);
    if (!feq(ls.ambient[0], 0) || !feq(ls.ambient[1], 0) ||
        !feq(ls.ambient[2], 0))
        return fail("reset clears scene ambient");
    efx_render_shutdown();
    return 0;
}

/* --- shadow fit / matrix helpers ----------------------------------- */

static void t_cross(float out[3], const float a[3], const float b[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static void t_normalize(float v[3]) {
    float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len > 0) {
        v[0] /= len;
        v[1] /= len;
        v[2] /= len;
    }
}

static void t_identity(float m[16]) {
    memset(m, 0, sizeof(float) * 16);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static int shadow_fit(void) {
    efx_camera3d cam;
    memset(&cam, 0, sizeof(cam));
    cam.pos[0] = 0; cam.pos[1] = 0.5f; cam.pos[2] = 6;
    cam.target[0] = 0; cam.target[1] = 0; cam.target[2] = 0;
    cam.fov = 55;
    cam.near_z = 0.1f;
    cam.far_z = 50;
    const float light[3] = {-0.5f, -1.0f, -0.3f};
    const float aspect = 4.0f / 3.0f;

    efx_shadow_fit fit0, fit_d, fit_f;
    if (!efx_shadow_fit_camera(&cam, aspect, light, NULL, 0, EFX_SHADOW_DISTANCE,
                               EFX_SHADOW_MAP_SIZE, 0, 0, &fit0))
        return fail("fit failed");
    if (!efx_shadow_fit_camera(&cam, aspect, light, NULL, 0, EFX_SHADOW_DISTANCE,
                               EFX_SHADOW_MAP_SIZE, 1, 0, &fit_d))
        return fail("fit depth remap failed");
    if (!efx_shadow_fit_camera(&cam, aspect, light, NULL, 0, EFX_SHADOW_DISTANCE,
                               EFX_SHADOW_MAP_SIZE, 0, 1, &fit_f))
        return fail("fit rt flip failed");

    if (!(fit0.extent > 0) || !(fit0.texel_world > 0) ||
        !(fit0.normal_bias > 0) || !(fit0.depth_bias > 0))
        return fail("fit constants");
    if (memcmp(fit0.lookup, fit_d.lookup, sizeof(fit0.lookup)) != 0 ||
        memcmp(fit0.lookup, fit_f.lookup, sizeof(fit0.lookup)) != 0)
        return fail("lookup must not depend on backend folds");
    for (int c = 0; c < 4; c++) {
        float want_d = 0.5f * fit0.raster[c * 4 + 2] +
                       0.5f * fit0.raster[c * 4 + 3];
        if (!feq(fit_d.raster[c * 4 + 2], want_d))
            return fail("depth fold row");
        if (!feq(fit_f.raster[c * 4 + 1], -fit0.raster[c * 4 + 1]))
            return fail("rt flip row");
    }

    /* The camera target is inside the fitted view. */
    float p[3] = {0, 0, 0}, uvz[3];
    if (!efx_shadow_transform_point(fit0.lookup, p, uvz))
        return fail("target transform");
    if (uvz[0] < 0 || uvz[0] > 1 || uvz[1] < 0 || uvz[1] > 1 ||
        uvz[2] < 0 || uvz[2] > 1)
        return fail("target outside map");

    /* All eight frustum corners stay inside x/y/z. */
    float fwd[3] = {cam.target[0] - cam.pos[0], cam.target[1] - cam.pos[1],
                    cam.target[2] - cam.pos[2]};
    t_normalize(fwd);
    float upw[3] = {0, 1, 0};
    float right[3], up[3];
    t_cross(right, fwd, upw);
    t_normalize(right);
    t_cross(up, right, fwd);
    t_normalize(up);
    float t = tanf(cam.fov * (float)(M_PI / 180.0) * 0.5f);
    for (int i = 0; i < 8; i++) {
        float shadow_far = cam.far_z < EFX_SHADOW_DISTANCE
                               ? cam.far_z
                               : EFX_SHADOW_DISTANCE;
        float d = (i & 4) ? shadow_far : cam.near_z;
        float hh = t * d, hw = hh * aspect;
        float sx = (i & 1) ? 1.0f : -1.0f;
        float sy = (i & 2) ? 1.0f : -1.0f;
        float c[3] = {
            cam.pos[0] + fwd[0] * d + right[0] * (sx * hw) + up[0] * (sy * hh),
            cam.pos[1] + fwd[1] * d + right[1] * (sx * hw) + up[1] * (sy * hh),
            cam.pos[2] + fwd[2] * d + right[2] * (sx * hw) + up[2] * (sy * hh),
        };
        if (!efx_shadow_transform_point(fit0.lookup, c, uvz))
            return fail("corner transform");
        if (uvz[0] < 0 || uvz[0] > 1 || uvz[1] < 0 || uvz[1] > 1 ||
            uvz[2] < 0 || uvz[2] > 1)
            return fail("frustum corner outside map");

        /* The raster matrices must put the same corners in clip space:
           x/y in [-1,1]; z in [-1,1] on GL, [0,1] after the depth fold. */
        if (!efx_shadow_transform_point(fit0.raster, c, uvz))
            return fail("raster transform");
        if (uvz[0] < -1 || uvz[0] > 1 || uvz[1] < -1 || uvz[1] > 1 ||
            uvz[2] < -1 || uvz[2] > 1)
            return fail("GL raster corner outside clip");
        if (!efx_shadow_transform_point(fit_d.raster, c, uvz))
            return fail("folded raster transform");
        if (uvz[2] < 0 || uvz[2] > 1)
            return fail("folded raster corner outside clip");
        if (!efx_shadow_transform_point(fit_f.raster, c, uvz))
            return fail("flipped raster transform");
        if (uvz[1] < -1 || uvz[1] > 1)
            return fail("flipped raster corner outside clip");
    }

    /* The near fit is smaller than a full-far-plane fit, and a receiver beyond
       the fixed range falls outside the map (treated as lit by the shader). */
    efx_shadow_fit fit_long;
    if (!efx_shadow_fit_camera(&cam, aspect, light, NULL, 0, cam.far_z,
                               EFX_SHADOW_MAP_SIZE, 0, 0, &fit_long))
        return fail("full-range fit failed");
    if (!(fit0.extent < fit_long.extent))
        return fail("bounded fit is not smaller");
    if (efx_shadow_fit_camera(&cam, aspect, light, NULL, 0, 0.0f,
                              EFX_SHADOW_MAP_SIZE, 0, 0, &fit0))
        return fail("zero shadow distance accepted");

    /* Caster depth coverage: a caster behind the camera still lands in z. */
    efx_shadow_bounds caster = {{-1, 0, 9}, {1, 3, 11}};
    efx_shadow_fit fitc;
    if (!efx_shadow_fit_camera(&cam, aspect, light, &caster, 1, EFX_SHADOW_DISTANCE,
                               EFX_SHADOW_MAP_SIZE, 0, 0, &fitc))
        return fail("fit with caster failed");
    float cc[3] = {0, 1.5f, 10};
    if (!efx_shadow_transform_point(fitc.lookup, cc, uvz))
        return fail("caster transform");
    if (uvz[2] < 0 || uvz[2] > 1)
        return fail("caster depth outside map");

    /* Vertical / near-vertical light uses the +Z fallback up. */
    const float vertical[3] = {0, -1, 0};
    const float near_vertical[3] = {0.001f, -1, 0};
    if (!efx_shadow_fit_camera(&cam, aspect, vertical, NULL, 0, EFX_SHADOW_DISTANCE,
                               EFX_SHADOW_MAP_SIZE, 0, 0, &fit0))
        return fail("vertical light fit");
    if (!efx_shadow_fit_camera(&cam, aspect, near_vertical, NULL, 0, EFX_SHADOW_DISTANCE,
                               EFX_SHADOW_MAP_SIZE, 0, 0, &fit0))
        return fail("near-vertical light fit");

    /* Texel snap: the light-space box center is a whole-texel multiple. */
    if (!efx_shadow_fit_camera(&cam, aspect, light, NULL, 0, EFX_SHADOW_DISTANCE, 16, 0, 0,
                               &fit0))
        return fail("texel-snap fit");
    for (int k = 0; k < 2; k++) {
        float units = fit0.light_center[k] / fit0.texel_world;
        if (fabsf(units - roundf(units)) > 1e-3f)
            return fail("texel snap center");
    }

    /* Degenerate inputs fail closed. */
    if (efx_shadow_fit_camera(&cam, aspect, light, NULL, 0, EFX_SHADOW_DISTANCE, 0, 0, 0, &fit0))
        return fail("zero map size accepted");
    if (efx_shadow_fit_camera(&cam, 0, light, NULL, 0, EFX_SHADOW_DISTANCE, 16, 0, 0, &fit0))
        return fail("zero aspect accepted");
    const float zero_dir[3] = {0, 0, 0};
    if (efx_shadow_fit_camera(&cam, aspect, zero_dir, NULL, 0, EFX_SHADOW_DISTANCE, 16, 0, 0,
                              &fit0))
        return fail("zero light dir accepted");

    float bmin[3] = {-1, -1, -1}, bmax[3] = {1, 1, 1};
    float ident[16], tmin[3], tmax[3];
    t_identity(ident);
    if (!efx_shadow_world_bounds(ident, bmin, bmax, tmin, tmax))
        return fail("world bounds identity");
    if (!feq(tmin[0], -1) || !feq(tmax[2], 1))
        return fail("world bounds values");
    ident[12] = 5;
    if (!efx_shadow_world_bounds(ident, bmin, bmax, tmin, tmax))
        return fail("world bounds translate");
    if (!feq(tmin[0], 4) || !feq(tmax[0], 6))
        return fail("world bounds translated values");
    float p2[3] = {1, 2, 3}, out2[3];
    t_identity(ident);
    if (!efx_shadow_transform_point(ident, p2, out2) ||
        !feq(out2[0], 1) || !feq(out2[1], 2) || !feq(out2[2], 3))
        return fail("point transform");
    memset(ident, 0, sizeof(ident));
    if (efx_shadow_world_bounds(ident, bmin, bmax, tmin, tmax))
        return fail("zero-w bounds accepted");
    return 0;
}

static int shadows_state(void) {
    install_mock_sink();
    if (efx_render_shadows()) return fail("shadows default disabled");
    efx_render_set_shadows(1);
    if (!efx_render_shadows()) return fail("shadows enable");
    /* frame rewind does not reset engine state (like lights/camera) */
    efx_render_begin_frame();
    if (!efx_render_shadows()) return fail("shadows persist across frame");
    /* explicit reset returns the documented default */
    efx_render_reset_state();
    if (efx_render_shadows()) return fail("shadows reset off");
    efx_render_set_shadows(0);
    if (efx_render_shadows()) return fail("shadows disable");
    efx_render_shutdown();
    return 0;
}

static int fog_state(void) {
    install_mock_sink();
    efx_fog f;
    efx_render_fog(&f);
    if (f.enabled) return fail("fog default disabled");

    memset(&f, 0, sizeof(f));
    f.enabled = 1;
    f.mode = EFX_FOG_LINEAR;
    f.color[0] = 0.4f; f.color[1] = 0.5f; f.color[2] = 0.6f; f.color[3] = 1;
    f.near_z = 2; f.far_z = 20;
    efx_render_set_fog(&f);
    efx_fog g;
    efx_render_fog(&g);
    if (!g.enabled || g.mode != EFX_FOG_LINEAR) return fail("fog set");
    if (!feq(g.color[1], 0.5f) || !feq(g.near_z, 2) || !feq(g.far_z, 20))
        return fail("fog values");

    /* replace: exp2 overwrites the whole state */
    memset(&f, 0, sizeof(f));
    f.enabled = 1;
    f.mode = EFX_FOG_EXP2;
    f.density = 0.05f;
    f.color[0] = 0.1f; f.color[3] = 1;
    efx_render_set_fog(&f);
    efx_render_fog(&g);
    if (g.mode != EFX_FOG_EXP2 || !feq(g.density, 0.05f))
        return fail("fog replaced");

    /* null / disabled clear */
    efx_render_set_fog(NULL);
    efx_render_fog(&g);
    if (g.enabled) return fail("null disables fog");

    /* record-time snapshot: the record carries the fog set at record time */
    memset(&f, 0, sizeof(f));
    f.enabled = 1;
    f.mode = EFX_FOG_LINEAR;
    f.color[0] = 0.9f; f.color[3] = 1;
    f.near_z = 1; f.far_z = 9;
    efx_render_set_fog(&f);
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t idx[3] = {0, 1, 2};
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9;
    s.positions = pos;
    s.indices_len = 3;
    s.indices = idx;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("mesh create");
    if (efx_render_mesh(m, NULL, NULL, 0, 1, 0) != EFX_RENDER_OK)
        return fail("record");
    efx_render_set_fog(NULL); /* later change must not alter the record */
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 1) return fail("record count");
    if (!recs[0].u.mesh.fog.enabled ||
        recs[0].u.mesh.fog.mode != EFX_FOG_LINEAR ||
        !feq(recs[0].u.mesh.fog.color[0], 0.9f) ||
        !feq(recs[0].u.mesh.fog.far_z, 9))
        return fail("fog snapshot in record");

    /* reset_state restores disabled fog */
    efx_render_end_frame();
    efx_render_shutdown();
    efx_render_set_fog(&f);
    efx_render_reset_state();
    efx_render_fog(&g);
    if (g.enabled) return fail("reset clears fog");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int fog_reference(void) {
    /* linear ramp: 0 at/below near, 1 at/beyond far, monotone between */
    efx_fog f;
    memset(&f, 0, sizeof(f));
    f.enabled = 1;
    f.mode = EFX_FOG_LINEAR;
    f.color[0] = 1; f.color[1] = 0; f.color[2] = 0; f.color[3] = 1;
    f.near_z = 10; f.far_z = 50;
    float c[4] = {0, 0, 1, 1}; /* blue -> blends toward red */
    efx_fog_apply(&f, 5, c);
    if (!feq(c[2], 1) || !feq(c[0], 0)) return fail("linear below near");
    efx_fog_apply(&f, 50, c);
    if (!feq(c[2], 0) || !feq(c[0], 1)) return fail("linear at far");
    c[0] = 0; c[2] = 1;
    efx_fog_apply(&f, 60, c);
    if (!feq(c[0], 1)) return fail("linear beyond far clamps");
    c[0] = 0; c[2] = 1;
    efx_fog_apply(&f, 30, c); /* midpoint */
    if (!feq(c[0], 0.5f) || !feq(c[2], 0.5f)) return fail("linear midpoint");
    efx_fog_apply(&f, 30, c);
    float mid[4] = {0, 0, 1, 1};
    efx_fog_apply(&f, 20, mid);
    if (!(c[0] > mid[0])) return fail("linear monotone");

    /* exp: 1 - exp(-density*d); d=0 -> no fog */
    memset(&f, 0, sizeof(f));
    f.enabled = 1;
    f.mode = EFX_FOG_EXP;
    f.density = 0.1f;
    f.color[0] = 1; f.color[3] = 1;
    c[0] = 0; c[2] = 1;
    efx_fog_apply(&f, 0, c);
    if (!feq(c[2], 1)) return fail("exp at zero distance");
    c[0] = 0; c[2] = 1;
    efx_fog_apply(&f, 10, c); /* factor = 1 - e^-1 = 0.6321 */
    if (!feq(c[0], 1.0f - expf(-1.0f))) return fail("exp formula");
    c[0] = 0; c[2] = 1;
    efx_fog_apply(&f, 100, c);
    if (!(c[0] > 0.99f)) return fail("exp asymptote");

    /* exp2: 1 - exp(-(density*d)^2) */
    f.mode = EFX_FOG_EXP2;
    c[0] = 0; c[2] = 1;
    efx_fog_apply(&f, 10, c); /* k = 1 -> 1 - e^-1 */
    if (!feq(c[0], 1.0f - expf(-1.0f))) return fail("exp2 formula");
    c[0] = 0; c[2] = 1;
    efx_fog_apply(&f, 5, c); /* k = 0.5 -> 1 - e^-0.25 */
    if (!feq(c[0], 1.0f - expf(-0.25f))) return fail("exp2 quarter");

    /* disabled fog is a no-op; alpha never changes */
    f.enabled = 0;
    c[0] = 0.25f; c[1] = 0.5f; c[2] = 0.75f; c[3] = 0.4f;
    efx_fog_apply(&f, 100, c);
    if (!feq(c[0], 0.25f) || !feq(c[3], 0.4f)) return fail("disabled no-op");

    /* unlit shade results carry no fog: the fog state is not part of
       efx_lighting_shade's inputs, and the lit/fog contract is call-site
       composition — assert the unlit bypass output is independent of fog */
    efx_material mat;
    efx_material_default(&mat);
    mat.unlit = 1;
    float out[4];
    float wp[3] = {0, 0, -50}; /* far away: would be fully fogged if applied */
    float cp[3] = {0, 0, 0};
    float n[3] = {0, 0, 1};
    float alb[4] = {1, 1, 1, 1};
    f.enabled = 1;
    f.mode = EFX_FOG_LINEAR;
    f.near_z = 1; f.far_z = 10;
    if (efx_lighting_shade(&mat, NULL, wp, n, cp, alb, NULL, 1.0f, out) != 0)
        return fail("unlit shade rc");
    if (!feq(out[0], 1) || !feq(out[2], 1)) return fail("unlit unfogged rgb");
    if (!feq(out[3], 1)) return fail("unlit alpha");
    return 0;
}

static int material_binding(void) {
    install_mock_sink();
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t idx[3] = {0, 1, 2};
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9;
    s.positions = pos;
    s.indices_len = 3;
    s.indices = idx;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("fixture");

    efx_material m;
    efx_material_default(&m);
    m.diffuse[0] = 0.25f;
    m.has_ambient_color = 1;
    m.ambient[0] = 0.125f;
    efx_meshdata_set_material(md, 0, &m, 1);
    if (!md->surfaces[0].has_material) return fail("meshdata material set");

    uint64_t h = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!h) return fail("mesh create");

    efx_material got;
    if (efx_render_mesh_surface_material(h, 0, &got) != 1)
        return fail("material carried over at upload");
    if (!feq(got.diffuse[0], 0.25f)) return fail("material value copied");
    if (!got.has_ambient_color || !feq(got.ambient[0], 0.125f))
        return fail("material ambient presence copied");

    /* rebind + null reset */
    efx_material m2;
    efx_material_default(&m2);
    m2.emissive[1] = 0.5f;
    if (efx_render_mesh_set_material(h, 0, &m2, 1) != EFX_RENDER_OK)
        return fail("rebind");
    if (efx_render_mesh_surface_material(h, 0, &got) != 1 ||
        !feq(got.emissive[1], 0.5f))
        return fail("rebind value");
    if (efx_render_mesh_set_material(h, 0, NULL, 0) != EFX_RENDER_OK)
        return fail("null reset");
    if (efx_render_mesh_surface_material(h, 0, &got) != 0)
        return fail("default after reset");
    if (!feq(got.diffuse[0], 1.0f) || !feq(got.diffuse[1], 1.0f))
        return fail("default material white diffuse");
    if (!feq(got.shininess, 32.0f)) return fail("default shininess");

    /* out-of-range index and dead handle */
    if (efx_render_mesh_set_material(h, 5, &m, 1) != EFX_RENDER_ERR_INDEX)
        return fail("index range");
    if (efx_render_mesh_set_material(h + 1, 0, &m, 1) != EFX_RENDER_ERR_HANDLE)
        return fail("dead handle");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int lighting_reference(void) {
    efx_material mat;
    efx_material_default(&mat);
    efx_light_set ls;
    memset(&ls, 0, sizeof(ls));
    float alb[4] = {1, 1, 1, 1};
    float out[4];
    float world[3] = {0, 0, 0};
    float cam[3] = {0, 0, 5};

    /* no lights: default material is black */
    float n[3] = {0, 0, 1};
    efx_lighting_shade(&mat, &ls, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0) || !feq(out[1], 0) || !feq(out[2], 0))
        return fail("no lights -> black");
    if (!feq(out[3], 1)) return fail("alpha = albedo alpha");

    /* head-on point light: full diffuse */
    ls.points[0].enabled = 1;
    ls.points[0].pos[0] = 0; ls.points[0].pos[1] = 0; ls.points[0].pos[2] = 1;
    ls.points[0].color[0] = 1; ls.points[0].color[1] = 1; ls.points[0].color[2] = 1;
    ls.points[0].range = 0;
    efx_lighting_shade(&mat, &ls, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 1) || !feq(out[1], 1) || !feq(out[2], 1))
        return fail("diffuse maximum");

    /* facing away: zero diffuse */
    float back[3] = {0, 0, -1};
    efx_lighting_shade(&mat, &ls, world, back, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0)) return fail("zero diffuse facing away");

    /* white albedo scaled by tint */
    float grey[4] = {0.5f, 0.5f, 0.5f, 1};
    efx_lighting_shade(&mat, &ls, world, n, cam, grey, NULL, 1.0f, out);
    if (!feq(out[0], 0.5f)) return fail("albedo scales diffuse");

    /* ambient-only flat */
    efx_material amb;
    efx_material_default(&amb);
    amb.has_ambient_color = 1;
    amb.ambient[0] = 0.5f; amb.ambient[1] = 0.5f; amb.ambient[2] = 0.5f;
    efx_light_set none;
    memset(&none, 0, sizeof(none));
    efx_lighting_shade(&amb, &none, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.5f) || !feq(out[1], 0.5f)) return fail("ambient flat");

    /* scene ambient is the default when the material supplies no colour */
    efx_light_set scene;
    memset(&scene, 0, sizeof(scene));
    scene.ambient[0] = 0.2f; scene.ambient[1] = 0.3f; scene.ambient[2] = 0.4f;
    efx_material inherit;
    efx_material_default(&inherit);
    efx_lighting_shade(&inherit, &scene, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.2f) || !feq(out[1], 0.3f) || !feq(out[2], 0.4f))
        return fail("scene ambient inherited");
    /* an explicit material colour, including black, replaces the scene */
    inherit.has_ambient_color = 1;
    inherit.ambient[0] = 0.05f; inherit.ambient[1] = 0.05f;
    inherit.ambient[2] = 0.05f;
    efx_lighting_shade(&inherit, &scene, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.05f)) return fail("material ambient overrides scene");
    inherit.ambient[0] = inherit.ambient[1] = inherit.ambient[2] = 0.0f;
    efx_lighting_shade(&inherit, &scene, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.0f)) return fail("explicit black overrides scene");
    /* map-only ambient inherits the scene colour and applies the map sample */
    efx_map_samples only_ambient;
    memset(&only_ambient, 0, sizeof(only_ambient));
    for (int c = 0; c < 3; c++) {
        only_ambient.ambient[c] = 1.0f;
        only_ambient.diffuse[c] = 1.0f;
        only_ambient.specular[c] = 1.0f;
        only_ambient.emissive[c] = 1.0f;
    }
    only_ambient.ambient[0] = 0.5f;
    only_ambient.mask_alpha = 1.0f;
    efx_material map_only;
    efx_material_default(&map_only);
    efx_lighting_shade(&map_only, &scene, world, n, cam, alb, &only_ambient,
                       1.0f, out);
    if (!feq(out[0], 0.1f) || !feq(out[1], 0.3f))
        return fail("scene ambient map modulation");

    /* emissive unmodulated by a dark albedo */
    efx_material em;
    efx_material_default(&em);
    em.diffuse[0] = em.diffuse[1] = em.diffuse[2] = 0;
    em.emissive[0] = 0.25f;
    float zero[4] = {0, 0, 0, 1};
    efx_lighting_shade(&em, &none, world, n, cam, zero, NULL, 1.0f, out);
    if (!feq(out[0], 0.25f)) return fail("emissive unmodulated");

    /* specular peak: H == N when L == V == N */
    efx_material spec;
    efx_material_default(&spec);
    spec.diffuse[0] = spec.diffuse[1] = spec.diffuse[2] = 0;
    spec.specular[0] = spec.specular[1] = spec.specular[2] = 1;
    spec.shininess = 32;
    efx_lighting_shade(&spec, &ls, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 1)) return fail("specular peak");

    /* attenuation reaches zero at range */
    ls.points[0].pos[2] = 4;   /* distance 4 */
    ls.points[0].range = 4;    /* atten = 1 - 4/4 = 0 */
    efx_lighting_shade(&mat, &ls, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0)) return fail("atten zero at range");
    ls.points[0].pos[2] = 2;   /* distance 2, range 4 -> atten 0.5 */
    efx_lighting_shade(&mat, &ls, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.5f)) return fail("atten half at range/2");

    /* directional-only: dir travels -Z, so L = +Z */
    efx_light_set dls;
    memset(&dls, 0, sizeof(dls));
    dls.directional.enabled = 1;
    dls.directional.dir[0] = 0; dls.directional.dir[1] = 0; dls.directional.dir[2] = -1;
    dls.directional.color[0] = 1; dls.directional.color[1] = 0; dls.directional.color[2] = 0;
    efx_lighting_shade(&mat, &dls, world, n, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 1) || !feq(out[1], 0)) return fail("directional");

    /* shadow factor scales only the directional diffuse/specular term */
    efx_light_set sls;
    memset(&sls, 0, sizeof(sls));
    sls.points[0].enabled = 1;
    sls.points[0].pos[0] = 0; sls.points[0].pos[1] = 0; sls.points[0].pos[2] = 1;
    sls.points[0].color[0] = 0.2f; sls.points[0].color[1] = 0.2f;
    sls.points[0].color[2] = 0.2f; sls.points[0].range = 0;
    sls.directional.enabled = 1;
    sls.directional.dir[0] = 0; sls.directional.dir[1] = 0;
    sls.directional.dir[2] = -1;
    sls.directional.color[0] = 0.6f; sls.directional.color[1] = 0.6f;
    sls.directional.color[2] = 0.6f;
    efx_material sm;
    efx_material_default(&sm);
    sm.has_ambient_color = 1;
    sm.ambient[0] = sm.ambient[1] = sm.ambient[2] = 0.1f;
    sm.diffuse[0] = sm.diffuse[1] = sm.diffuse[2] = 0.5f;
    float lit[4], dark[4], half_lit[4];
    efx_lighting_shade(&sm, &sls, world, n, cam, alb, NULL, 1.0f, lit);
    efx_lighting_shade(&sm, &sls, world, n, cam, alb, NULL, 0.0f, dark);
    efx_lighting_shade(&sm, &sls, world, n, cam, alb, NULL, 0.5f, half_lit);
    for (int c = 0; c < 3; c++) {
        float dir = lit[c] - dark[c];
        if (!feq(half_lit[c] - dark[c], dir * 0.5f))
            return fail("shadow factor scales directional term");
        if (!(dark[c] > 0.0f))
            return fail("point/ambient survive shadow");
    }

    /* unlit bypass: diffuse × map × albedo, lights/ambient/emissive ignored */
    efx_material un;
    efx_material_default(&un);
    un.unlit = 1;
    un.diffuse[0] = 0.25f; un.diffuse[1] = 0.5f; un.diffuse[2] = 0.75f;
    un.has_ambient_color = 1;
    un.ambient[0] = un.ambient[1] = un.ambient[2] = 1.0f;
    un.emissive[0] = un.emissive[1] = un.emissive[2] = 1.0f;
    float half[4] = {0.5f, 0.5f, 0.5f, 1};
    efx_lighting_shade(&un, &ls, world, back, cam, half, NULL, 1.0f, out);
    if (!feq(out[0], 0.125f) || !feq(out[1], 0.25f) || !feq(out[2], 0.375f))
        return fail("unlit diffuse x albedo, lights ignored");
    efx_map_samples um;
    for (int c = 0; c < 3; c++) {
        um.ambient[c] = 1.0f;
        um.diffuse[c] = 0.5f;
        um.specular[c] = 1.0f;
        um.emissive[c] = 1.0f;
    }
    um.mask_alpha = 1.0f;
    um.has_mask = 0;
    none.ambient[0] = none.ambient[1] = none.ambient[2] = 1.0f;
    efx_lighting_shade(&un, &none, world, n, cam, alb, &um, 1.0f, out);
    if (!feq(out[0], 0.125f) || !feq(out[1], 0.25f) || !feq(out[2], 0.375f))
        return fail("unlit map multiplies diffuse");
    return 0;
}

/* add-toon-shading: per-light diffuse transfer, hard/soft bands, and the
 * unchanged channels around it */
static int lighting_toon(void) {
    efx_material mat;
    efx_material_default(&mat);
    float alb[4] = {1, 1, 1, 1};
    float world[3] = {0, 0, 0};
    float cam[3] = {0, 0, 5};
    float out[4];

    efx_light_set ls;
    memset(&ls, 0, sizeof(ls));
    ls.points[0].enabled = 1;
    ls.points[0].pos[0] = 0;
    ls.points[0].pos[1] = 0;
    ls.points[0].pos[2] = 1;
    ls.points[0].color[0] = 1;
    ls.points[0].color[1] = 1;
    ls.points[0].color[2] = 1;
    ls.points[0].range = 0;

    float n40[3] = {0.9165151f, 0, 0.4f};
    float n50[3] = {0.8660254f, 0, 0.5f};
    float n60[3] = {0.8f, 0, 0.6f};

    /* disabled ignores the band values and returns the Phong N·L factor */
    mat.toon_enabled = 0;
    mat.toon_threshold = 0.9f;
    mat.toon_softness = 0.0f;
    efx_lighting_shade(&mat, &ls, world, n50, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.5f)) return fail("toon off is Phong");

    /* hard step at 0.5 */
    mat.toon_enabled = 1;
    mat.toon_threshold = 0.5f;
    mat.toon_softness = 0.0f;
    efx_lighting_shade(&mat, &ls, world, n40, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.0f)) return fail("toon hard below");
    efx_lighting_shade(&mat, &ls, world, n50, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 1.0f)) return fail("toon hard at edge");
    efx_lighting_shade(&mat, &ls, world, n60, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 1.0f)) return fail("toon hard above");

    /* soft band: smoothstep(0.4, 0.6, x) */
    mat.toon_softness = 0.1f;
    efx_lighting_shade(&mat, &ls, world, n40, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.0f)) return fail("toon soft low edge");
    efx_lighting_shade(&mat, &ls, world, n50, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.5f)) return fail("toon soft midpoint");
    efx_lighting_shade(&mat, &ls, world, n60, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 1.0f)) return fail("toon soft high edge");

    /* a back-facing light stays dark even at threshold 0 / softness 0 */
    mat.toon_threshold = 0.0f;
    mat.toon_softness = 0.0f;
    float back[3] = {0, 0, -1};
    efx_lighting_shade(&mat, &ls, world, back, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.0f)) return fail("toon back light stays dark");

    /* per-light: the point's 0.5 band and the directional's 1.0 band are
       ramped independently, so a 0.25 diffuse sums to 0.375 */
    efx_light_set two;
    memset(&two, 0, sizeof(two));
    two.points[0] = ls.points[0];
    two.directional.enabled = 1;
    two.directional.dir[0] = -n50[0];
    two.directional.dir[1] = 0;
    two.directional.dir[2] = -n50[2];
    two.directional.color[0] = 1;
    two.directional.color[1] = 1;
    two.directional.color[2] = 1;
    mat.toon_threshold = 0.5f;
    mat.toon_softness = 0.1f;
    mat.diffuse[0] = mat.diffuse[1] = mat.diffuse[2] = 0.25f;
    efx_lighting_shade(&mat, &two, world, n50, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.375f)) return fail("toon per-light transfer");

    /* shadow factor multiplies after the ramp: at N·L = 0.6 the point
       contributes 0.25 and the directional contributes 0.25*S, so S=0.5
       gives 0.375. Ramping after the shadow would see T(0.3) = 0. */
    two.directional.dir[0] = 0;
    two.directional.dir[1] = 0;
    two.directional.dir[2] = -1;
    efx_lighting_shade(&mat, &two, world, n60, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.5f)) return fail("toon lit sum");
    efx_lighting_shade(&mat, &two, world, n60, cam, alb, NULL, 0.5f, out);
    if (!feq(out[0], 0.375f)) return fail("toon shadow after ramp");

    /* ambient and emissive stay flat regardless of the band */
    efx_material flat;
    efx_material_default(&flat);
    flat.toon_enabled = 1;
    flat.has_ambient_color = 1;
    flat.ambient[0] = flat.ambient[1] = flat.ambient[2] = 0.1f;
    flat.emissive[0] = flat.emissive[1] = flat.emissive[2] = 0.2f;
    efx_light_set none;
    memset(&none, 0, sizeof(none));
    efx_lighting_shade(&flat, &none, world, n50, cam, alb, NULL, 1.0f, out);
    if (!feq(out[0], 0.3f)) return fail("toon ambient/emissive flat");

    /* specular stays Blinn-Phong even below the diffuse band: 45-degree
       light/camera gives H = N (specular peak) with N·L ~= 0.707 */
    efx_material spec;
    efx_material_default(&spec);
    spec.toon_enabled = 1;
    spec.toon_threshold = 0.9f;
    spec.toon_softness = 0.0f;
    spec.diffuse[0] = spec.diffuse[1] = spec.diffuse[2] = 0.0f;
    spec.specular[0] = spec.specular[1] = spec.specular[2] = 1.0f;
    spec.shininess = 32.0f;
    efx_light_set dl;
    memset(&dl, 0, sizeof(dl));
    dl.directional.enabled = 1;
    dl.directional.dir[0] = -0.7071068f;
    dl.directional.dir[1] = 0;
    dl.directional.dir[2] = -0.7071068f;
    dl.directional.color[0] = 1;
    dl.directional.color[1] = 1;
    dl.directional.color[2] = 1;
    float n[3] = {0, 0, 1};
    float cam45[3] = {-0.7071068f, 0, 0.7071068f};
    efx_lighting_shade(&spec, &dl, world, n, cam45, alb, NULL, 1.0f, out);
    if (!feq(out[0], 1.0f)) return fail("toon specular unmodified");

    /* unlit wins over toon */
    efx_material un;
    efx_material_default(&un);
    un.unlit = 1;
    un.diffuse[0] = 0.25f;
    un.diffuse[1] = 0.5f;
    un.diffuse[2] = 0.75f;
    un.toon_enabled = 1;
    float unlit_out[4];
    efx_lighting_shade(&un, &ls, world, back, cam, alb, NULL, 1.0f, unlit_out);
    un.toon_enabled = 0;
    efx_lighting_shade(&un, &ls, world, back, cam, alb, NULL, 1.0f, out);
    if (!feq(unlit_out[0], out[0]) || !feq(unlit_out[1], out[1]) ||
        !feq(unlit_out[2], out[2]))
        return fail("toon ignored when unlit");
    return 0;
}

/* F4b: default/explicit/copied map handles (design D5) */
static int material_maps(void) {
    static const uint8_t px[4] = {255, 255, 255, 255};
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t idx[3] = {0, 1, 2};

    efx_material m;
    efx_material_default(&m);
    if (m.ambient_map || m.diffuse_map || m.specular_map || m.emissive_map ||
        m.alpha_mask)
        return fail("default has no maps");

    install_mock_sink();
    uint64_t tex = efx_render_texture_create(1, 1, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!tex) return fail("texture create");
    m.diffuse_map = tex;
    m.alpha_mask = tex;
    efx_material copy = m;
    if (copy.diffuse_map != tex || copy.alpha_mask != tex)
        return fail("copy preserves map handles");

    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9; s.positions = pos;
    s.indices_len = 3; s.indices = idx;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("fixture");
    efx_meshdata_set_material(md, 0, &m, 1);
    if (md->surfaces[0].material.diffuse_map != tex ||
        md->surfaces[0].material.alpha_mask != tex)
        return fail("meshdata records map handles");

    uint64_t h = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!h) return fail("mesh create");
    efx_material got;
    if (efx_render_mesh_surface_material(h, 0, &got) != 1 ||
        got.diffuse_map != tex || got.alpha_mask != tex)
        return fail("mesh carries map handles");
    efx_render_mesh_destroy(h);
    efx_render_texture_destroy(tex);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* F4b: bound maps retain their texture; release drains the count (design D6) */
static int map_retention(void) {
    static const uint8_t px[4] = {255, 255, 255, 255};
    float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    uint32_t idx[3] = {0, 1, 2};

    install_mock_sink();
    uint64_t tex = efx_render_texture_create(1, 1, px, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!tex) return fail("texture create");
    if (efx_render_texture_ref_count(tex) != 0) return fail("fresh ref count");

    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9; s.positions = pos;
    s.indices_len = 3; s.indices = idx;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return fail("fixture");
    efx_material m;
    efx_material_default(&m);
    m.diffuse_map = tex;
    efx_meshdata_set_material(md, 0, &m, 1);
    if (efx_render_texture_ref_count(tex) != 1)
        return fail("meshdata retains map");

    uint64_t h = efx_render_mesh_create(md);
    if (!h) return fail("mesh create");
    if (efx_render_texture_ref_count(tex) != 2)
        return fail("mesh retains map");
    efx_meshdata_destroy(md);
    if (efx_render_texture_ref_count(tex) != 1)
        return fail("meshdata release on destroy");

    /* destroy while bound: script handle dead, native still resolvable */
    if (efx_render_texture_destroy(tex) != EFX_RENDER_OK)
        return fail("destroy while bound");
    if (efx_render_texture_alive(tex)) return fail("dead script handle");
    if (!efx_render_texture_native(tex)) return fail("retained native");
    if (g_tex_destroyed != 0) return fail("native not released yet");

    /* unbind: count drains, deferred native release fires at frame end */
    efx_material plain;
    efx_material_default(&plain);
    if (efx_render_mesh_set_material(h, 0, &plain, 1) != EFX_RENDER_OK)
        return fail("rebind");
    if (efx_render_texture_ref_count(tex) != 0) return fail("ref count drains");
    efx_render_mesh_destroy(h);
    efx_render_end_frame();
    if (g_tex_destroyed != 1) return fail("native released after unbind");
    efx_render_shutdown();
    return 0;
}

/* F4b: CPU reference map modulation and alpha-mask boundary (design D8) */
static int lighting_maps(void) {
    efx_material mat;
    efx_material_default(&mat); /* white diffuse, black ambient/spec/emissive */
    efx_light_set ls;
    memset(&ls, 0, sizeof(ls));
    ls.points[0].enabled = 1;
    ls.points[0].pos[0] = 0; ls.points[0].pos[1] = 0; ls.points[0].pos[2] = 1;
    ls.points[0].color[0] = 1; ls.points[0].color[1] = 1; ls.points[0].color[2] = 1;
    ls.points[0].range = 0;
    float n[3] = {0, 0, 1};
    float world[3] = {0, 0, 0};
    float cam[3] = {0, 0, 5};
    float alb[4] = {1, 1, 1, 1};
    float out[4];
    efx_map_samples neutral;
    for (int c = 0; c < 3; c++) {
        neutral.ambient[c] = 1.0f;
        neutral.diffuse[c] = 1.0f;
        neutral.specular[c] = 1.0f;
        neutral.emissive[c] = 1.0f;
    }
    neutral.mask_alpha = 1.0f;
    neutral.has_mask = 0;

    /* neutral explicit samples equal the NULL (F4a) path */
    float ref[4];
    if (efx_lighting_shade(&mat, &ls, world, n, cam, alb, NULL, 1.0f, ref) != 0)
        return fail("NULL maps not discarded");
    if (efx_lighting_shade(&mat, &ls, world, n, cam, alb, &neutral, 1.0f, out) != 0)
        return fail("neutral maps not discarded");
    if (!feq(out[0], ref[0]) || !feq(out[1], ref[1]) || !feq(out[2], ref[2]))
        return fail("neutral maps equal NULL");

    /* a diffuse map scales exactly the diffuse channel */
    efx_map_samples maps = neutral;
    maps.diffuse[0] = 0.25f; maps.diffuse[1] = 0.5f; maps.diffuse[2] = 0.75f;
    efx_lighting_shade(&mat, &ls, world, n, cam, alb, &maps, 1.0f, out);
    if (!feq(out[0], 0.25f) || !feq(out[1], 0.5f) || !feq(out[2], 0.75f))
        return fail("diffuse map scales diffuse");

    /* an emissive map scales exactly emissive (unmodulated by albedo) */
    efx_material em;
    efx_material_default(&em);
    em.diffuse[0] = em.diffuse[1] = em.diffuse[2] = 0;
    em.emissive[0] = 1.0f;
    efx_light_set none;
    memset(&none, 0, sizeof(none));
    efx_map_samples emap = neutral;
    emap.emissive[0] = 0.5f;
    efx_lighting_shade(&em, &none, world, n, cam, alb, &emap, 1.0f, out);
    if (!feq(out[0], 0.5f)) return fail("emissive map scales emissive");

    /* ambient map scales ambient */
    efx_material am;
    efx_material_default(&am);
    am.has_ambient_color = 1;
    am.ambient[0] = am.ambient[1] = am.ambient[2] = 1.0f;
    efx_map_samples amap = neutral;
    amap.ambient[0] = 0.25f;
    efx_lighting_shade(&am, &none, world, n, cam, alb, &amap, 1.0f, out);
    if (!feq(out[0], 0.25f) || !feq(out[1], 1.0f)) return fail("ambient map scales ambient");

    /* ambient strength mixes the map toward fully unoccluded */
    am.ambient_map_strength = 0.5f;
    amap.ambient[0] = 0.2f;
    efx_lighting_shade(&am, &none, world, n, cam, alb, &amap, 1.0f, out);
    if (!feq(out[0], 0.6f) || !feq(out[1], 1.0f)) return fail("ambient strength");
    am.ambient_map_strength = 0.0f;
    efx_lighting_shade(&am, &none, world, n, cam, alb, &amap, 1.0f, out);
    if (!feq(out[0], 1.0f)) return fail("ambient strength zero");

    /* AO affects only ambient: direct and emissive are identical */
    am.ambient_map_strength = 1.0f;
    am.ambient[0] = am.ambient[1] = am.ambient[2] = 0.1f;
    amap.ambient[0] = amap.ambient[1] = amap.ambient[2] = 0.2f;
    am.diffuse[0] = am.diffuse[1] = am.diffuse[2] = 0.1f;
    am.emissive[0] = am.emissive[1] = am.emissive[2] = 0.05f;
    efx_map_samples no_ao = neutral;
    float ao_lit[4], no_ao_lit[4];
    efx_lighting_shade(&am, &ls, world, n, cam, alb, &amap, 1.0f, ao_lit);
    efx_lighting_shade(&am, &ls, world, n, cam, alb, &no_ao, 1.0f, no_ao_lit);
    for (int c = 0; c < 3; c++) {
        if (!feq(no_ao_lit[c] - ao_lit[c], 0.1f * (1.0f - 0.2f)))
            return fail("AO affects only ambient");
    }

    /* specular map scales exactly the specular peak */
    efx_material sp;
    efx_material_default(&sp);
    sp.diffuse[0] = sp.diffuse[1] = sp.diffuse[2] = 0;
    sp.specular[0] = sp.specular[1] = sp.specular[2] = 1.0f;
    efx_map_samples smap = neutral;
    smap.specular[0] = 0.5f;
    efx_lighting_shade(&sp, &ls, world, n, cam, alb, &smap, 1.0f, out);
    if (!feq(out[0], 0.5f)) return fail("specular map scales specular");

    /* alpha-mask boundary: < 0.5 discards, >= 0.5 keeps the fragment.
       Output alpha is mode-gated (material-alpha-modes): opaque saturates
       to 1, blend honors diffuse.a × albedo.a. */
    efx_map_samples mask = neutral;
    mask.has_mask = 1;
    mask.mask_alpha = 0.49f;
    if (efx_lighting_shade(&mat, &ls, world, n, cam, alb, &mask, 1.0f, out) != 1)
        return fail("mask below 0.5 discards");
    mask.mask_alpha = 0.5f;
    float half_alpha[4] = {1, 1, 1, 0.5f};
    if (efx_lighting_shade(&mat, &ls, world, n, cam, half_alpha, &mask, 1.0f, out) != 0)
        return fail("mask at 0.5 keeps");
    if (!feq(out[3], 1.0f)) return fail("opaque mode saturates alpha");

    /* blend mode honors the alpha product and ignores the mask discard */
    efx_material bm;
    efx_material_default(&bm);
    bm.alpha_mode = EFX_ALPHA_BLEND;
    bm.diffuse[3] = 0.5f;
    float vert_alpha[4] = {1, 1, 1, 0.8f};
    mask.mask_alpha = 0.0f; /* would discard in opaque/mask */
    if (efx_lighting_shade(&bm, &ls, world, n, cam, vert_alpha, &mask, 1.0f, out) != 0)
        return fail("blend mode ignores mask discard");
    if (!feq(out[3], 0.4f)) return fail("blend alpha = diffuse x albedo alpha");
    bm.diffuse[3] = 0.9f;
    if (efx_lighting_shade(&bm, &ls, world, n, cam, vert_alpha, &mask, 1.0f, out) != 0)
        return fail("blend shade");
    if (!feq(out[3], 0.72f)) return fail("blend alpha clamps at 1 via product");
    /* mask mode still discards on the same sample */
    efx_material mm;
    efx_material_default(&mm);
    mm.alpha_mode = EFX_ALPHA_MASK;
    if (efx_lighting_shade(&mm, &ls, world, n, cam, alb, &mask, 1.0f, out) != 1)
        return fail("mask mode discards below 0.5");
    return 0;
}

/* ------------------------------------------------- F5a render targets */

static int render_target_lifecycle(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    /* validation: 0 / negative / oversized rejected */
    if (efx_render_target_create(0, 64) != 0) return fail("zero width accepted");
    if (efx_render_target_create(64, -1) != 0) return fail("negative height accepted");
    if (efx_render_target_create(EFX_RENDER_MAX_TARGET_SIZE + 1, 8) != 0)
        return fail("oversize accepted");
    uint64_t rt = efx_render_target_create(512, 256);
    if (!rt) return fail("create");
    if (!efx_render_target_alive(rt)) return fail("alive after create");
    int w = 0, h = 0;
    efx_render_target_size(rt, &w, &h);
    if (w != 512 || h != 256) return fail("size");
    if (!efx_render_sample_alive(rt)) return fail("sample alive");
    efx_render_sample_size(rt, &w, &h);
    if (w != 512 || h != 256) return fail("sample size");
    if (efx_render_sample_native(rt) == NULL) return fail("sample native");
    /* destroyed handles and unknown handles do not resolve */
    if (efx_render_target_alive(0xdeadbeef)) return fail("stale handle alive");
    if (efx_render_target_destroy(rt) != EFX_RENDER_OK) return fail("destroy");
    if (efx_render_target_alive(rt)) return fail("alive after destroy");
    if (efx_render_target_destroy(rt) != EFX_RENDER_OK) return fail("destroy idempotent");
    efx_render_end_frame();
    if (g_rt_created != 1 || g_rt_destroyed != 1) return fail("sink create/destroy counts");
    efx_render_shutdown();
    return 0;
}

static int target_deferred_release(void) {
    install_mock_sink();
    uint64_t rt = efx_render_target_create(64, 64);
    uint64_t tex = efx_render_texture_create(4, 4, NULL, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!rt || !tex) return fail("fixtures");
    /* binding an RT as a material map retains it (F4b rule extended) */
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t mesh = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!mesh) return fail("mesh");
    efx_material mat;
    efx_material_default(&mat);
    mat.diffuse_map = rt;
    if (efx_render_mesh_set_material(mesh, 0, &mat, 1) != EFX_RENDER_OK)
        return fail("bind");
    if (efx_render_target_ref_count(rt) != 1) return fail("bind ref count");
    /* destroy while bound: the script handle dies immediately, but the
       native storage is retained until the binding releases (the F4b
       texture rule, extended) */
    if (efx_render_target_destroy(rt) != EFX_RENDER_OK) return fail("destroy bound");
    if (efx_render_target_alive(rt)) return fail("alive after destroy");
    if (efx_render_target_ref_count(rt) != 1) return fail("ref count lost");
    if (g_rt_destroyed != 0) return fail("native released while bound");
    /* unbinding releases; native release lands at frame end */
    if (efx_render_mesh_set_material(mesh, 0, NULL, 0) != EFX_RENDER_OK)
        return fail("unbind");
    if (efx_render_target_ref_count(rt) != 0) return fail("ref count after unbind");
    efx_render_end_frame();
    if (g_rt_destroyed != 1) return fail("native release after unbind");
    efx_render_shutdown();
    return 0;
}

static int segmentation(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    uint64_t rt = efx_render_target_create(64, 64);
    uint64_t tex = efx_render_texture_create(4, 4, NULL, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!rt || !tex) return fail("fixtures");
    /* screen quad, target segment, screen quad again */
    efx_render_quad(0, 0, 8, 8, tex, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    if (efx_render_begin_target(rt) != EFX_RENDER_OK) return fail("begin");
    efx_render_quad(0, 0, 8, 8, tex, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    if (efx_render_end_target() != EFX_RENDER_OK) return fail("end");
    efx_render_quad(0, 0, 8, 8, tex, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);

    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 5) return fail("record count");
    if (recs[0].type != EFX_RECORD_QUAD || recs[0].target != 0)
        return fail("screen quad before segment");
    if (recs[1].type != EFX_RECORD_BEGIN_TARGET || recs[1].target != rt)
        return fail("begin control record");
    if (recs[2].type != EFX_RECORD_QUAD || recs[2].target != rt)
        return fail("quad carries target tag");
    if (recs[3].type != EFX_RECORD_END_TARGET || recs[3].target != rt)
        return fail("end control record");
    if (recs[4].type != EFX_RECORD_QUAD || recs[4].target != 0)
        return fail("screen quad after segment");
    /* keys equal record order */
    for (int i = 0; i < count; i++) {
        if (recs[i].sort_key != (uint32_t)i) return fail("sort keys");
    }
    /* active target follows begin/end */
    if (efx_render_active_target() != 0) return fail("active after end");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int viewport3d(void) {
    install_mock_sink();
    efx_render_set_viewport(200, 100);
    efx_render_reset_state();
    efx_render_begin_frame();
    efx_camera2d cam = {100, 100, 50, 50, 1, 0};
    efx_render_set_camera(&cam);
    efx_viewport3d vp;

    /* no viewport: full surface and its aspect */
    efx_render_viewport3d(&vp);
    if (vp.x != 0 || vp.y != 0 || vp.w != 200 || vp.h != 100 ||
        !feq(vp.aspect, 2.0f))
        return fail("full viewport");

    /* 1:1 and fractional/non-uniform mapping */
    efx_camera2d cam1 = {200, 100, 100, 50, 1, 0};
    efx_render_set_camera(&cam1);
    if (efx_render_set_viewport3d(1, 10, 20, 30, 40) != EFX_RENDER_OK)
        return fail("set viewport");
    efx_render_viewport3d(&vp);
    if (vp.x != 10 || vp.y != 20 || vp.w != 30 || vp.h != 40 ||
        !feq(vp.aspect, 0.75f))
        return fail("1:1 viewport");
    efx_render_set_camera(&cam);
    if (efx_render_set_viewport3d(1, 0.25f, 0.25f, 10, 10) != EFX_RENDER_OK)
        return fail("fractional viewport");
    efx_render_viewport3d(&vp);
    if (vp.x != 0 || vp.y != 0 || vp.w != 20 || vp.h != 10 ||
        !feq(vp.aspect, 2.0f))
        return fail("fractional viewport bounds");

    /* partially outside and empty */
    if (efx_render_set_viewport3d(1, -20, 40, 30, 30) != EFX_RENDER_OK)
        return fail("outside viewport");
    efx_render_viewport3d(&vp);
    if (vp.x != 0 || vp.y != 40 || vp.w != 20 || vp.h != 30)
        return fail("outside viewport bounds");
    if (efx_render_set_viewport3d(1, 0, 0, 0, 10) != EFX_RENDER_OK)
        return fail("empty viewport");
    efx_render_viewport3d(&vp);
    if (vp.w != 0 || vp.h != 10 || !feq(vp.aspect, 0.0f))
        return fail("empty viewport bounds");

    /* invalid set preserves the previous viewport */
    efx_render_set_camera(&cam1);
    if (efx_render_set_viewport3d(1, 1, 2, 3, 4) != EFX_RENDER_OK)
        return fail("reset viewport");
    if (efx_render_set_viewport3d(1, 0, 0, -1, 4) != EFX_RENDER_ERR_ARG)
        return fail("negative viewport accepted");
    efx_render_viewport3d(&vp);
    if (vp.x != 1 || vp.y != 2 || vp.w != 3 || vp.h != 4)
        return fail("failed viewport set changed state");

    /* persistent across frames, reset by a game swap */
    efx_render_begin_frame();
    efx_render_viewport3d(&vp);
    if (vp.x != 1 || vp.y != 2 || vp.w != 3 || vp.h != 4)
        return fail("viewport did not persist across frames");
    efx_render_reset_state();
    efx_render_viewport3d(&vp);
    if (vp.w != 200 || vp.h != 100)
        return fail("game swap did not reset viewport");

    /* 3D records snapshot the resolved viewport */
    efx_camera2d defcam = {0, 0, 0, 0, 1, 0};
    efx_render_set_camera(&defcam);
    efx_render_set_viewport3d(1, 10, 20, 30, 40);
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t mesh = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!mesh) return fail("mesh create");
    if (efx_render_mesh(mesh, NULL, NULL, 0, 1, 0) != EFX_RENDER_OK)
        return fail("mesh record");
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (recs[count - 1].u.mesh.viewport.x != 10 ||
        recs[count - 1].u.mesh.viewport.y != 20 ||
        recs[count - 1].u.mesh.viewport.w != 30 ||
        recs[count - 1].u.mesh.viewport.h != 40)
        return fail("mesh viewport snapshot");
    uint64_t white = efx_render_white_texture();
    float bpos[3] = {0, 0, 0};
    float bnormal[3] = {0, 0, 1};
    if (!white ||
        efx_render_billboard(white, bpos, 1, 1, NULL, 0, EFX_FACING_VIEW,
                             bnormal, 1, NULL, 0, EFX_BLEND_INHERIT, 0) !=
            EFX_RENDER_OK)
        return fail("billboard record");
    recs = efx_render_records(&count);
    if (recs[count - 1].u.billboard.viewport.x != 10 ||
        recs[count - 1].u.billboard.viewport.w != 30)
        return fail("billboard viewport snapshot");

    /* culling uses the viewport aspect */
    efx_render_reset_state();
    efx_render_set_viewport(200, 100);
    efx_render_set_camera3d(&(efx_camera3d){
        .pos = {0, 0, 5}, .target = {0, 0, 0}, .fov = 60,
        .near_z = 0.1f, .far_z = 100});
    efx_meshdata *bmd = make_two_surface_mesh();
    efx_meshdata_set_bounds(bmd, (float[]){1.0f, -0.5f, -0.5f},
                            (float[]){1.2f, 0.5f, 0.5f});
    uint64_t bmesh = efx_render_mesh_create(bmd);
    efx_meshdata_destroy(bmd);
    if (!bmesh) return fail("bounded mesh create");
    efx_render_begin_frame();
    if (efx_render_mesh(bmesh, NULL, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("full-aspect cull draw");
    recs = efx_render_records(&count);
    if (count != 1) return fail("full-aspect mesh culled");
    efx_render_begin_frame();
    efx_render_set_viewport3d(1, 0, 0, 10, 100);
    if (efx_render_mesh(bmesh, NULL, NULL, 0, 1, 1) != EFX_RENDER_OK)
        return fail("narrow-aspect cull draw");
    recs = efx_render_records(&count);
    if (count != 0) return fail("narrow-aspect mesh not culled");

    /* the shadow fit consumes the same aspect: narrow and wide viewports
       produce different orthographic coverage for the same camera */
    efx_camera3d scam = {
        .pos = {0, 0, 5}, .target = {0, 0, 0}, .fov = 60,
        .near_z = 0.1f, .far_z = 100};
    float light[3] = {0, -1, -0.2f};
    efx_shadow_fit fit_wide, fit_narrow;
    if (!efx_shadow_fit_camera(&scam, 2.0f, light, NULL, 0,
                               EFX_SHADOW_DISTANCE, EFX_SHADOW_MAP_SIZE, 0, 0,
                               &fit_wide) ||
        !efx_shadow_fit_camera(&scam, 0.5f, light, NULL, 0,
                               EFX_SHADOW_DISTANCE, EFX_SHADOW_MAP_SIZE, 0, 0,
                               &fit_narrow))
        return fail("shadow fit aspect");
    if (memcmp(fit_wide.lookup, fit_narrow.lookup,
               sizeof(fit_wide.lookup)) == 0)
        return fail("shadow fit ignored aspect");

    /* screenRay uses the live viewport and its surface aspect */
    efx_render_reset_state();
    efx_render_set_viewport(200, 100);
    efx_render_set_camera3d(&(efx_camera3d){
        .pos = {0, 0, 5}, .target = {0, 0, 0}, .fov = 60,
        .near_z = 0.1f, .far_z = 100});
    float origin[3], dir[3];
    if (efx_render_screen_ray(50, 50, 100, 100, origin, dir) != 0)
        return fail("screenRay center");
    if (!feq(dir[0], 0.0f) || !feq(dir[1], 0.0f) || !(dir[2] < 0.0f))
        return fail("screenRay center direction");
    if (efx_render_set_viewport3d(1, 25, 25, 50, 50) != EFX_RENDER_OK)
        return fail("screenRay viewport");
    if (efx_render_screen_ray(50, 50, 100, 100, origin, dir) != 0 ||
        !feq(dir[0], 0.0f) || !(dir[2] < 0.0f))
        return fail("screenRay viewport center");
    if (efx_render_screen_ray(25, 50, 100, 100, origin, dir) != 0 ||
        !(dir[0] < 0.0f))
        return fail("screenRay viewport edge");
    efx_render_set_viewport3d(1, 0, 0, 0, 10);
    if (efx_render_screen_ray(50, 50, 100, 100, origin, dir) != -3)
        return fail("screenRay empty viewport");

    efx_render_mesh_destroy(mesh);
    efx_render_mesh_destroy(bmesh);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int clip_rect(void) {
    install_mock_sink();
    efx_render_set_viewport(100, 100);
    efx_render_begin_frame();
    int count = 0;
    const efx_record *recs;

    /* 1:1 surface mapping and the record snapshot */
    if (efx_render_set_clip_rect(1, 10, 20, 30, 40) != EFX_RENDER_OK)
        return fail("set clip");
    efx_render_quad(0, 0, 100, 100, 0, NULL, 0, 1, NULL, 0, 50, 50,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (count != 1) return fail("quad count");
    if (recs[0].u.quad.clip_x != 10 || recs[0].u.quad.clip_y != 20 ||
        recs[0].u.quad.clip_w != 30 || recs[0].u.quad.clip_h != 40)
        return fail("1:1 clip bounds");

    /* camera state does not move the frame-space clip */
    efx_camera2d cam = {100, 100, 25, 35, 2, 30};
    efx_render_set_camera(&cam);
    efx_render_quad(20, 20, 10, 10, 0, NULL, 0, 1, NULL, 0, 5, 5,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[1].u.quad.clip_x != 10 || recs[1].u.quad.clip_y != 20 ||
        recs[1].u.quad.clip_w != 30 || recs[1].u.quad.clip_h != 40)
        return fail("camera moved clip");

    /* replacement, not intersection */
    if (efx_render_set_clip_rect(1, 0, 0, 50, 50) != EFX_RENDER_OK)
        return fail("replace clip");
    efx_render_quad(0, 0, 100, 100, 0, NULL, 0, 1, NULL, 0, 50, 50,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[2].u.quad.clip_w != 50 || recs[2].u.quad.clip_h != 50)
        return fail("replace clip bounds");

    /* shape triangle records carry the same resolved clip */
    float tri[6] = {0, 0, 10, 0, 0, 10};
    if (efx_render_shape_triangles(tri, 3, NULL, 0, EFX_BLEND_INHERIT) !=
        EFX_RENDER_OK)
        return fail("shape clip record");
    recs = efx_render_records(&count);
    if (recs[3].u.triangles.clip_x != 0 || recs[3].u.triangles.clip_y != 0 ||
        recs[3].u.triangles.clip_w != 50 || recs[3].u.triangles.clip_h != 50)
        return fail("triangle clip bounds");

    /* null clears */
    if (efx_render_set_clip_rect(0, 0, 0, 0, 0) != EFX_RENDER_OK)
        return fail("clear clip");
    efx_render_quad(0, 0, 100, 100, 0, NULL, 0, 1, NULL, 0, 50, 50,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[4].u.quad.clip_w != 100 || recs[4].u.quad.clip_h != 100)
        return fail("clear clip bounds");

    /* a failed set preserves the previous clip */
    if (efx_render_set_clip_rect(1, 10, 10, 20, 20) != EFX_RENDER_OK)
        return fail("reset clip");
    if (efx_render_set_clip_rect(1, 0, 0, -1, 10) != EFX_RENDER_ERR_ARG)
        return fail("negative clip accepted");
    efx_render_quad(0, 0, 100, 100, 0, NULL, 0, 1, NULL, 0, 50, 50,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[5].u.quad.clip_w != 20 || recs[5].u.quad.clip_h != 20)
        return fail("failed set changed clip");

    /* fractional frame-to-surface scaling uses the pixel-center rule */
    efx_camera2d scaled = {100, 100, 50, 50, 1, 0};
    efx_render_set_camera(&scaled);
    efx_render_set_viewport(200, 100);
    if (efx_render_set_clip_rect(1, 0.25f, 0.25f, 10, 10) != EFX_RENDER_OK)
        return fail("fractional clip");
    efx_render_quad(0, 0, 100, 100, 0, NULL, 0, 1, NULL, 0, 50, 50,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[6].u.quad.clip_x != 0 || recs[6].u.quad.clip_y != 0 ||
        recs[6].u.quad.clip_w != 20 || recs[6].u.quad.clip_h != 10)
        return fail("fractional clip bounds");

    /* partly outside and empty clips clamp to a zero-extent scissor */
    if (efx_render_set_clip_rect(1, 90, 90, 20, 20) != EFX_RENDER_OK)
        return fail("outside clip");
    efx_render_quad(0, 0, 100, 100, 0, NULL, 0, 1, NULL, 0, 50, 50,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[7].u.quad.clip_w != 20 || recs[7].u.quad.clip_h != 10)
        return fail("outside clip bounds");
    if (efx_render_set_clip_rect(1, 0, 0, 0, 10) != EFX_RENDER_OK)
        return fail("empty clip");
    efx_render_quad(0, 0, 100, 100, 0, NULL, 0, 1, NULL, 0, 50, 50,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[8].u.quad.clip_w != 0 || recs[8].u.quad.clip_h != 10)
        return fail("empty clip bounds");

    /* a clip change splits an otherwise identical run */
    efx_render_set_viewport(100, 100);
    efx_render_begin_frame();
    efx_render_set_clip_rect(1, 0, 0, 10, 10);
    efx_render_quad(0, 0, 10, 10, 0, NULL, 0, 1, NULL, 0, 5, 5,
                    EFX_BLEND_INHERIT, 0);
    efx_render_set_clip_rect(1, 20, 20, 10, 10);
    efx_render_quad(0, 0, 10, 10, 0, NULL, 0, 1, NULL, 0, 5, 5,
                    EFX_BLEND_INHERIT, 0);
    int run_count = 0;
    const efx_draw_run *runs = efx_render_runs(&run_count);
    if (run_count != 2) return fail("clip did not split runs");
    if (runs[0].clip_x != 0 || runs[1].clip_x != 20)
        return fail("run clip bounds");

    /* frame reset: no clip leaks into the next frame */
    efx_render_begin_frame();
    efx_render_quad(0, 0, 10, 10, 0, NULL, 0, 1, NULL, 0, 5, 5,
                    EFX_BLEND_INHERIT, 0);
    recs = efx_render_records(&count);
    if (recs[0].u.quad.clip_x != 0 || recs[0].u.quad.clip_y != 0 ||
        recs[0].u.quad.clip_w != 100 || recs[0].u.quad.clip_h != 100)
        return fail("frame reset clip bounds");

    /* render target: the default frame follows the target extent */
    efx_camera2d defcam = {0, 0, 0, 0, 1, 0};
    efx_render_set_camera(&defcam);
    uint64_t rt = efx_render_target_create(50, 50);
    if (!rt) return fail("rt create");
    if (efx_render_begin_target(rt) != EFX_RENDER_OK) return fail("rt begin");
    if (efx_render_set_clip_rect(1, 5, 6, 10, 11) != EFX_RENDER_OK)
        return fail("rt clip");
    efx_render_quad(0, 0, 50, 50, 0, NULL, 0, 1, NULL, 0, 25, 25,
                    EFX_BLEND_INHERIT, 0);
    if (efx_render_end_target() != EFX_RENDER_OK) return fail("rt end");
    recs = efx_render_records(&count);
    if (recs[count - 2].u.quad.clip_x != 5 ||
        recs[count - 2].u.quad.clip_y != 6 ||
        recs[count - 2].u.quad.clip_w != 10 ||
        recs[count - 2].u.quad.clip_h != 11)
        return fail("target clip bounds");

    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int target_redirection(void) {
    install_mock_sink();
    efx_render_set_viewport(1024, 600);
    uint64_t rt = efx_render_target_create(256, 128);
    if (!rt) return fail("create");
    /* the default camera frame follows the active target */
    if (efx_render_begin_target(rt) != EFX_RENDER_OK) return fail("begin");
    efx_render_quad(0, 0, 8, 8, 0, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (recs[count - 1].u.quad.frame_w != 256 ||
        recs[count - 1].u.quad.frame_h != 128)
        return fail("default frame follows target");
    /* the BEGIN record value-snapshots the clear color (design D3) */
    float blue[4] = {0, 0, 1, 1};
    efx_render_set_clear_color(blue);
    if (efx_render_end_target() != EFX_RENDER_OK) return fail("end");
    if (efx_render_begin_target(rt) != EFX_RENDER_OK) return fail("begin 2");
    float red[4] = {1, 0, 0, 1};
    efx_render_set_clear_color(red); /* later change must not leak backward */
    if (efx_render_end_target() != EFX_RENDER_OK) return fail("end 2");
    recs = efx_render_records(&count);
    int begins = 0;
    for (int i = 0; i < count; i++) {
        if (recs[i].type == EFX_RECORD_BEGIN_TARGET) {
            const float *c = recs[i].u.begin_target.clear;
            if (begins == 1 && !feq(c[2], 1.0f)) return fail("first clear snapshot");
            if (begins == 2 && !feq(c[0], 1.0f)) return fail("second clear snapshot");
            begins++;
        }
    }
    if (begins != 2) return fail("begin count");
    /* error states: nesting and unbalanced end */
    if (efx_render_begin_target(rt) != EFX_RENDER_OK) return fail("begin 3");
    if (efx_render_begin_target(rt) != EFX_RENDER_ERR_NESTED) return fail("nested accepted");
    if (efx_render_end_target() != EFX_RENDER_OK) return fail("end 3");
    if (efx_render_end_target() != EFX_RENDER_ERR_STATE) return fail("unbalanced accepted");
    /* handle validation */
    if (efx_render_begin_target(0x1234) != EFX_RENDER_ERR_HANDLE)
        return fail("bad handle accepted");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int feedback_guard(void) {
    install_mock_sink();
    uint64_t rt = efx_render_target_create(64, 64);
    uint64_t tex = efx_render_texture_create(4, 4, NULL, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!rt || !tex) return fail("fixtures");
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t mesh = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!mesh) return fail("mesh");
    /* off-target draws are unaffected */
    if (efx_render_quad(0, 0, 8, 8, rt, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0) != EFX_RENDER_OK)
        return fail("sampling a non-active target must succeed");
    /* quad sampling the active target is rejected at record time */
    if (efx_render_begin_target(rt) != EFX_RENDER_OK) return fail("begin");
    int before = 0;
    efx_render_records(&before);
    if (efx_render_quad(0, 0, 8, 8, rt, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0) !=
        EFX_RENDER_ERR_FEEDBACK)
        return fail("quad feedback accepted");
    /* a mesh whose maps sample the active target is rejected too */
    efx_material mat;
    efx_material_default(&mat);
    mat.diffuse_map = rt;
    efx_render_mesh_set_material(mesh, 0, &mat, 1);
    if (efx_render_mesh(mesh, NULL, NULL, 0, 1, 0) != EFX_RENDER_ERR_FEEDBACK)
        return fail("mesh feedback accepted");
    int after = 0;
    efx_render_records(&after);
    if (before != after) return fail("rejected draw recorded something");
    if (efx_render_end_target() != EFX_RENDER_OK) return fail("end");
    /* outside the segment the same draws record */
    if (efx_render_quad(0, 0, 8, 8, rt, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0) != EFX_RENDER_OK)
        return fail("sampling after end must succeed");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int post_registry(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_post_entry e;
    memset(&e, 0, sizeof(e));
    e.effect = EFX_POST_COLOR_FILTER;
    e.mix = 1.0f;
    e.u.color_filter.brightness = 1.0f;
    e.u.color_filter.contrast = 1.0f;
    e.u.color_filter.saturation = 1.0f;
    e.u.color_filter.tint[0] = 1.0f;
    e.u.color_filter.tint[1] = 1.0f;
    e.u.color_filter.tint[2] = 1.0f;
    e.u.color_filter.tint[3] = 1.0f;
    if (efx_render_set_post_effects(&e, 1) != EFX_POST_OK)
        return fail("valid colorFilter rejected");
    efx_post_entry got[EFX_POST_MAX_ENTRIES];
    int n = 0;
    efx_render_post_effects(got, &n);
    if (n != 1 || got[0].effect != EFX_POST_COLOR_FILTER)
        return fail("stored chain");
    /* unknown effect is rejected and leaves the previous chain */
    efx_post_entry bad = e;
    bad.effect = 99;
    if (efx_render_set_post_effects(&bad, 1) != EFX_POST_ERR_UNKNOWN)
        return fail("unknown effect accepted");
    efx_render_post_effects(got, &n);
    if (n != 1 || got[0].effect != EFX_POST_COLOR_FILTER)
        return fail("previous chain lost on unknown effect");
    /* count cap */
    efx_post_entry many[EFX_POST_MAX_ENTRIES + 1];
    for (int i = 0; i <= EFX_POST_MAX_ENTRIES; i++) many[i] = e;
    if (efx_render_set_post_effects(many, EFX_POST_MAX_ENTRIES + 1) !=
        EFX_POST_ERR_COUNT)
        return fail("over-long chain accepted");
    /* option bounds */
    efx_post_entry blur;
    memset(&blur, 0, sizeof(blur));
    blur.effect = EFX_POST_BLUR;
    blur.mix = 1.0f;
    blur.u.blur.radius = 0.0f;
    if (efx_render_set_post_effects(&blur, 1) != EFX_POST_ERR_RANGE)
        return fail("radius 0 accepted");
    blur.u.blur.radius = 65.0f;
    if (efx_render_set_post_effects(&blur, 1) != EFX_POST_ERR_RANGE)
        return fail("radius 65 accepted");
    blur.u.blur.radius = 4.0f;
    if (efx_render_set_post_effects(&blur, 1) != EFX_POST_OK)
        return fail("valid blur rejected");
    efx_post_entry bloom;
    memset(&bloom, 0, sizeof(bloom));
    bloom.effect = EFX_POST_BLOOM;
    bloom.mix = 1.0f;
    bloom.u.bloom.threshold = 1.5f;
    bloom.u.bloom.strength = 0.5f;
    if (efx_render_set_post_effects(&bloom, 1) != EFX_POST_ERR_RANGE)
        return fail("threshold 1.5 accepted");
    bloom.u.bloom.threshold = 0.8f;
    bloom.u.bloom.strength = 1.5f;
    if (efx_render_set_post_effects(&bloom, 1) != EFX_POST_ERR_RANGE)
        return fail("strength 1.5 accepted");
    efx_post_entry neg = e;
    neg.u.color_filter.brightness = -1.0f;
    if (efx_render_set_post_effects(&neg, 1) != EFX_POST_ERR_RANGE)
        return fail("negative brightness accepted");
    neg = e;
    neg.u.color_filter.tint[0] = 2.0f;
    if (efx_render_set_post_effects(&neg, 1) != EFX_POST_ERR_RANGE)
        return fail("tint > 1 accepted");
    neg = e;
    neg.mix = 1.5f;
    if (efx_render_set_post_effects(&neg, 1) != EFX_POST_ERR_RANGE)
        return fail("mix > 1 accepted");
    /* snapshot: the caller's buffer is copied in, not referenced */
    e.u.color_filter.brightness = 1.0f;
    efx_render_set_post_effects(&e, 1);
    e.u.color_filter.brightness = 0.25f;
    efx_render_post_effects(got, &n);
    if (!feq(got[0].u.color_filter.brightness, 1.0f))
        return fail("entry not snapshotted");
    /* clear */
    if (efx_render_set_post_effects(NULL, 0) != EFX_POST_OK)
        return fail("clear failed");
    efx_render_post_effects(got, &n);
    if (n != 0) return fail("chain not cleared");
    efx_render_shutdown();
    return 0;
}

static int post_fast_path(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    /* nothing set: inactive, and no scene target is ever allocated */
    if (efx_render_post_active()) return fail("active with defaults");
    if (efx_render_post_scene_handle() != 0)
        return fail("scene target allocated on the fast path");
    efx_post_entry e;
    memset(&e, 0, sizeof(e));
    e.effect = EFX_POST_BLUR;
    e.mix = 1.0f;
    e.u.blur.radius = 2.0f;
    if (efx_render_set_post_effects(&e, 1) != EFX_POST_OK)
        return fail("set blur");
    if (!efx_render_post_active()) return fail("chain did not engage");
    /* the scene target is allocated lazily by the resolve (here, directly) */
    uint64_t scene = efx_render_post_scene_target(320, 240);
    if (!scene) return fail("scene target create");
    if (efx_render_post_scene_handle() != scene)
        return fail("scene handle mismatch");
    /* clearing the chain returns to the fast path (scale still 1) */
    efx_render_set_post_effects(NULL, 0);
    if (efx_render_post_active()) return fail("active after clear");
    /* a render scale alone engages the scene target */
    if (efx_render_set_render_scale(0.5f, EFX_FILTER_NEAREST) != EFX_POST_OK)
        return fail("set scale");
    if (!efx_render_post_active()) return fail("scale did not engage");
    efx_render_set_render_scale(1.0f, EFX_FILTER_LINEAR);
    if (efx_render_post_active()) return fail("scale 1 still active");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int post_render_scale(void) {
    install_mock_sink();
    if (efx_render_set_render_scale(0.0f, EFX_FILTER_LINEAR) !=
        EFX_POST_ERR_RANGE)
        return fail("scale 0 accepted");
    if (efx_render_set_render_scale(2.5f, EFX_FILTER_LINEAR) !=
        EFX_POST_ERR_RANGE)
        return fail("scale 2.5 accepted");
    if (efx_render_set_render_scale(-1.0f, EFX_FILTER_LINEAR) !=
        EFX_POST_ERR_RANGE)
        return fail("negative scale accepted");
    if (efx_render_set_render_scale(INFINITY, EFX_FILTER_LINEAR) !=
        EFX_POST_ERR_RANGE)
        return fail("infinite scale accepted");
    if (efx_render_set_render_scale(1.0f, 99) != EFX_POST_ERR_FILTER)
        return fail("unknown filter accepted");
    if (efx_render_set_render_scale(0.5f, EFX_FILTER_NEAREST) != EFX_POST_OK)
        return fail("valid scale rejected");
    float sc = 0;
    int f = -1;
    efx_render_render_scale(&sc, &f);
    if (!feq(sc, 0.5f) || f != EFX_FILTER_NEAREST)
        return fail("scale state");
    /* a rejected call leaves the previous scale in effect */
    if (efx_render_set_render_scale(0.0f, EFX_FILTER_LINEAR) !=
        EFX_POST_ERR_RANGE)
        return fail("second scale 0 accepted");
    efx_render_render_scale(&sc, &f);
    if (!feq(sc, 0.5f) || f != EFX_FILTER_NEAREST)
        return fail("scale state changed on failure");
    efx_render_shutdown();
    return 0;
}

static int post_surface_size(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    int w = 0, h = 0;
    efx_render_surface_size(&w, &h);
    if (w != 640 || h != 480) return fail("default surface size");
    efx_render_set_render_scale(0.5f, EFX_FILTER_LINEAR);
    efx_render_surface_size(&w, &h);
    if (w != 320 || h != 240) return fail("half surface size");
    efx_render_set_render_scale(1.5f, EFX_FILTER_LINEAR);
    efx_render_surface_size(&w, &h);
    if (w != 960 || h != 720) return fail("upscaled surface size");
    /* the scene target clamps at the engine's max target dimension */
    efx_render_set_viewport(2560, 1440);
    efx_render_set_render_scale(2.0f, EFX_FILTER_LINEAR);
    efx_render_surface_size(&w, &h);
    if (w != EFX_RENDER_MAX_TARGET_SIZE || h != 2880)
        return fail("clamped surface size");
    /* normal 2x supersampling is uncapped */
    efx_render_set_viewport(640, 480);
    efx_render_surface_size(&w, &h);
    if (w != 1280 || h != 960) return fail("2x surface size");
    /* a chain alone (scale 1) keeps the surface size */
    efx_render_set_render_scale(1.0f, EFX_FILTER_LINEAR);
    efx_post_entry e;
    memset(&e, 0, sizeof(e));
    e.effect = EFX_POST_BLUR;
    e.mix = 1.0f;
    e.u.blur.radius = 3.0f;
    efx_render_set_post_effects(&e, 1);
    efx_render_surface_size(&w, &h);
    if (w != 640 || h != 480) return fail("chain changed surface size");
    /* the active render target still wins (segments render raw) */
    uint64_t rt = efx_render_target_create(100, 50);
    efx_render_begin_target(rt);
    efx_render_surface_size(&w, &h);
    if (w != 100 || h != 50) return fail("active target surface size");
    efx_render_end_target();
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int post_user_target_raw(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    uint64_t rt = efx_render_target_create(64, 64);
    uint64_t tex = efx_render_texture_create(4, 4, NULL, EFX_TEX_WRAP_REPEAT, EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!rt || !tex) return fail("fixtures");
    efx_post_entry e;
    memset(&e, 0, sizeof(e));
    e.effect = EFX_POST_BLUR;
    e.mix = 1.0f;
    e.u.blur.radius = 4.0f;
    if (efx_render_set_post_effects(&e, 1) != EFX_POST_OK)
        return fail("set chain");
    if (!efx_render_post_active()) return fail("chain not active");
    /* a chained frame: a screen quad, a user-target segment, then a screen
       sample of that target */
    efx_render_quad(0, 0, 8, 8, tex, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    if (efx_render_begin_target(rt) != EFX_RENDER_OK) return fail("begin");
    efx_render_quad(0, 0, 8, 8, tex, NULL, 0, 1, NULL, 0, 4, 4, EFX_BLEND_INHERIT, 0);
    if (efx_render_end_target() != EFX_RENDER_OK) return fail("end");
    efx_render_quad(0, 0, 64, 64, rt, NULL, 0, 1, NULL, 0, 32, 32, EFX_BLEND_INHERIT, 0);

    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    int saw_begin = 0, saw_end = 0, seg_quads = 0, screen_quads = 0;
    for (int i = 0; i < count; i++) {
        if (recs[i].type == EFX_RECORD_BEGIN_TARGET) {
            if (recs[i].target != rt) return fail("begin target tag");
            saw_begin = 1;
        } else if (recs[i].type == EFX_RECORD_END_TARGET) {
            if (recs[i].target != rt) return fail("end target tag");
            saw_end = 1;
        } else if (recs[i].type == EFX_RECORD_QUAD) {
            if (recs[i].target == rt) {
                seg_quads++;
            } else if (recs[i].target == 0) {
                screen_quads++;
            } else {
                return fail("unexpected quad target");
            }
        }
    }
    if (!saw_begin || !saw_end) return fail("segment controls missing");
    /* the user segment renders raw (its own records, its own target); only the
       two default-surface records go through the scene-target resolve */
    if (seg_quads != 1) return fail("segment quad not tagged to its target");
    if (screen_quads != 2) return fail("default-surface quads");
    /* the chain is engine state and the default surface stays the scene size */
    int w = 0, h = 0;
    efx_render_surface_size(&w, &h);
    if (w != 640 || h != 480) return fail("chained default surface size");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* ------------------------------------------------------- F7 skinning */

/* design D1: bind-local reconstruction from inverse bind matrices */
static int skin_bind_local(void) {
    int nodes[2] = {1, 2};
    int parents[2] = {-1, 0};
    float ib[32];
    memset(ib, 0, sizeof(ib));
    ib[0] = ib[5] = ib[10] = ib[15] = 1.0f;
    ib[13] = -1.0f; /* joint 0 world bind T(0,1,0) */
    ib[16] = ib[21] = ib[26] = ib[31] = 1.0f;
    ib[16 + 13] = -2.0f; /* joint 1 world bind T(0,2,0) */
    efx_rig rig;
    memset(&rig, 0, sizeof(rig));
    rig.joint_count = 2;
    rig.joint_nodes = nodes;
    rig.joint_parents = parents;
    rig.inverse_bind = ib;

    float local[32];
    if (efx_skin_bind_local(&rig, local) != 0) return fail("bind local");
    if (!feq(local[13], 1.0f) || !feq(local[16 + 13], 1.0f))
        return fail("bind local translations");
    if (!feq(local[0], 1.0f) || !feq(local[16 + 0], 1.0f))
        return fail("bind local identity");

    /* a singular inverse_bind falls back to identity for that joint */
    memset(ib, 0, 16 * sizeof(float));
    ib[16] = ib[21] = ib[26] = ib[31] = 1.0f;
    ib[16 + 13] = -2.0f;
    if (efx_skin_bind_local(&rig, local) != 0) return fail("bind local 2");
    if (!feq(local[0], 1.0f) || !feq(local[13], 0.0f))
        return fail("singular identity fallback");
    if (!feq(local[16 + 13], 2.0f))
        return fail("singular parent fallback");
    return 0;
}

/* design D2/D5: LINEAR/STEP sampling with time wrapping */
static int skin_sampling(void) {
    int nodes[1] = {0};
    int parents[1] = {-1};
    float ib[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    static float ttimes[3] = {0.0f, 0.5f, 1.0f};
    static float tvals[9] = {0, 0, 0, 0, 2, 0, 0, 4, 0};
    efx_anim_channel tch;
    memset(&tch, 0, sizeof(tch));
    tch.target_node = 0;
    tch.path = EFX_ANIM_PATH_TRANSLATION;
    tch.interpolation = EFX_ANIM_INTERP_LINEAR;
    tch.components = 3;
    tch.times_len = 3;
    tch.values_len = 9;
    tch.times = ttimes;
    tch.values = tvals;
    efx_animation_clip clip = {"move", NULL, 1, &tch};
    efx_rig rig;
    memset(&rig, 0, sizeof(rig));
    rig.joint_count = 1;
    rig.joint_nodes = nodes;
    rig.joint_parents = parents;
    rig.inverse_bind = ib;
    rig.clip_count = 1;
    rig.clips = &clip;

    float palette[16];
    efx_pose_sample s = {0, 0.25f, 1.0f};
    if (efx_skin_evaluate(&rig, &s, 1, palette) != 0) return fail("eval");
    if (!feq(palette[13], 1.0f)) return fail("linear midpoint");
    s.time = 0.75f;
    efx_skin_evaluate(&rig, &s, 1, palette);
    if (!feq(palette[13], 3.0f)) return fail("linear three-quarter");
    s.time = 1.25f; /* wraps to 0.25 */
    efx_skin_evaluate(&rig, &s, 1, palette);
    if (!feq(palette[13], 1.0f)) return fail("time wrap");
    s.time = 1.0f; /* exactly the clip length wraps back to 0 */
    efx_skin_evaluate(&rig, &s, 1, palette);
    if (!feq(palette[13], 0.0f)) return fail("clip length wraps");

    /* STEP holds the previous keyframe until the next one; the clip length is
       the max over channels, so the rotation channel's second key is reachable
       within [0.5, 1) */
    static float rtimes[2] = {0.0f, 0.5f};
    static float rvals[8] = {0, 0, 0, 1, 0, 0, 0.70710678f, 0.70710678f};
    efx_anim_channel rch;
    memset(&rch, 0, sizeof(rch));
    rch.target_node = 0;
    rch.path = EFX_ANIM_PATH_ROTATION;
    rch.interpolation = EFX_ANIM_INTERP_STEP;
    rch.components = 4;
    rch.times_len = 2;
    rch.values_len = 8;
    rch.times = rtimes;
    rch.values = rvals;
    efx_anim_channel both[2] = {tch, rch};
    efx_animation_clip turn = {"turn", NULL, 2, both};
    rig.clips = &turn;
    s.time = 0.25f;
    efx_skin_evaluate(&rig, &s, 1, palette);
    if (!feq(palette[0], 1.0f) || !feq(palette[1], 0.0f))
        return fail("step hold");
    s.time = 0.75f;
    efx_skin_evaluate(&rig, &s, 1, palette);
    /* 90 degrees about z: column 0 = (0,1,0), column 1 = (-1,0,0) */
    if (!feq(palette[0], 0.0f) || !feq(palette[1], 1.0f) ||
        !feq(palette[4], -1.0f) || !feq(palette[5], 0.0f))
        return fail("step next keyframe");
    return 0;
}

/* a clip channel may target a node outside the skin joint set, including a
 * node index above the highest joint node. Such channels are ignored and must
 * never index the node->joint map out of bounds (B1: the old code read past
 * the map and could write a garbage joint index into the pose arrays). */
static int skin_invalid_target(void) {
    int nodes[1] = {0};
    int parents[1] = {-1};
    float ib[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    static float times[1] = {0.0f};
    static float values[3] = {1.0f, 2.0f, 3.0f};
    efx_anim_channel ch;
    memset(&ch, 0, sizeof(ch));
    ch.target_node = 99; /* far beyond the only joint node (0) */
    ch.path = EFX_ANIM_PATH_TRANSLATION;
    ch.interpolation = EFX_ANIM_INTERP_LINEAR;
    ch.components = 3;
    ch.times_len = 1;
    ch.values_len = 3;
    ch.times = times;
    ch.values = values;
    efx_animation_clip clip = {"outside", NULL, 1, &ch};
    efx_rig rig;
    memset(&rig, 0, sizeof(rig));
    rig.joint_count = 1;
    rig.joint_nodes = nodes;
    rig.joint_parents = parents;
    rig.inverse_bind = ib;
    rig.clip_count = 1;
    rig.clips = &clip;

    float palette[16];
    efx_pose_sample s = {0, 0.0f, 1.0f};
    if (efx_skin_evaluate(&rig, &s, 1, palette) != 0)
        return fail("evaluate out-of-set channel");
    /* the out-of-set channel is ignored: the joint stays at its bind pose */
    for (int i = 0; i < 16; i++) {
        float want = (i % 5 == 0) ? 1.0f : 0.0f;
        if (!feq(palette[i], want)) return fail("out-of-set channel applied");
    }

    /* a non-joint node that is still inside the map is ignored too */
    ch.target_node = 3;
    if (efx_skin_evaluate(&rig, &s, 1, palette) != 0)
        return fail("evaluate non-joint channel");
    if (!feq(palette[13], 0.0f)) return fail("non-joint channel applied");
    return 0;
}

/* design D3/D4: LBS with per-vertex weight normalization */
static int skin_lbs(void) {
    float bind[14] = {1, 1, 1, 0, 1, 0, 0, 0, 0, 0, 1, 1, 1, 1};
    float out[14];
    uint32_t joints[4] = {0, 1, 0, 0};
    float palette[32];
    memset(palette, 0, sizeof(palette));
    palette[0] = palette[5] = palette[10] = palette[15] = 1.0f;
    palette[12] = 1.0f; /* joint 0: T(1,0,0) */
    palette[16] = palette[21] = palette[26] = palette[31] = 1.0f;
    palette[16 + 13] = 2.0f; /* joint 1: T(0,2,0) */

    float w[4] = {0.25f, 0.75f, 0.0f, 0.0f};
    efx_skin_surface(bind, 1, joints, w, palette, 2, out);
    if (!feq(out[0], 1.25f) || !feq(out[1], 2.5f) || !feq(out[2], 1.0f))
        return fail("weighted position");
    if (!feq(out[3], 0.0f) || !feq(out[4], 1.0f) || !feq(out[5], 0.0f))
        return fail("weighted normal");

    /* zero-sum vertex stays at bind */
    float z[4] = {0, 0, 0, 0};
    efx_skin_surface(bind, 1, joints, z, palette, 2, out);
    if (!feq(out[0], 1.0f) || !feq(out[1], 1.0f)) return fail("zero-sum bind");

    /* weights normalize: {1,1} behaves like {0.5,0.5} */
    float w2[4] = {1.0f, 1.0f, 0.0f, 0.0f};
    efx_skin_surface(bind, 1, joints, w2, palette, 2, out);
    if (!feq(out[0], 1.5f) || !feq(out[1], 2.0f))
        return fail("weight normalization");
    return 0;
}

/* design D5: single sample vs weighted blend, negative weight rejected */
static int skin_pose_blend(void) {
    int nodes[1] = {0};
    int parents[1] = {-1};
    float ib[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    static float t0[3] = {0, 1, 0};
    static float t1[3] = {0, 3, 0};
    static float times[1] = {0.0f};
    efx_anim_channel c0, c1;
    memset(&c0, 0, sizeof(c0));
    memset(&c1, 0, sizeof(c1));
    c0.target_node = c1.target_node = 0;
    c0.path = c1.path = EFX_ANIM_PATH_TRANSLATION;
    c0.components = c1.components = 3;
    c0.times_len = c1.times_len = 1;
    c0.values_len = c1.values_len = 3;
    c0.times = c1.times = times;
    c0.values = t0;
    c1.values = t1;
    efx_animation_clip clips[2] = {{"a", NULL, 1, &c0},
                                   {"b", NULL, 1, &c1}};
    efx_rig rig;
    memset(&rig, 0, sizeof(rig));
    rig.joint_count = 1;
    rig.joint_nodes = nodes;
    rig.joint_parents = parents;
    rig.inverse_bind = ib;
    rig.clip_count = 2;
    rig.clips = clips;

    float palette[16];
    efx_pose_sample samples[2] = {{0, 0.0f, 1.0f}, {1, 0.0f, 3.0f}};
    if (efx_skin_evaluate(&rig, samples, 2, palette) != 0)
        return fail("blend eval");
    if (!feq(palette[13], 2.5f)) return fail("weighted blend value");

    /* a single sample ignores its weight */
    samples[0].weight = 100.0f;
    efx_skin_evaluate(&rig, &samples[0], 1, palette);
    if (!feq(palette[13], 1.0f)) return fail("single sample weight ignored");

    /* negative weight rejected */
    efx_pose_sample bad[2] = {{0, 0.0f, 1.0f}, {1, 0.0f, -0.5f}};
    if (efx_skin_evaluate(&rig, bad, 2, palette) != -3)
        return fail("negative weight accepted");
    return 0;
}

/* --------------------------------------------- F7 renderer integration */

static efx_rig *make_test_rig(void) {
    efx_rig *rig = calloc(1, sizeof(efx_rig));
    if (!rig) return NULL;
    rig->joint_count = 1;
    rig->joint_nodes = malloc(sizeof(int));
    rig->joint_parents = malloc(sizeof(int));
    rig->joint_names = calloc(1, sizeof(char *));
    rig->inverse_bind = calloc(16, sizeof(float));
    if (!rig->joint_nodes || !rig->joint_parents || !rig->joint_names ||
        !rig->inverse_bind) {
        efx_rig_free(rig);
        return NULL;
    }
    rig->joint_names[0] = malloc(5);
    if (!rig->joint_names[0]) {
        efx_rig_free(rig);
        return NULL;
    }
    memcpy(rig->joint_names[0], "Root", 5);
    rig->joint_nodes[0] = 0;
    rig->joint_parents[0] = -1;
    rig->inverse_bind[0] = rig->inverse_bind[5] = 1.0f;
    rig->inverse_bind[10] = rig->inverse_bind[15] = 1.0f;

    float *times = malloc(sizeof(float));
    float *vals = malloc(3 * sizeof(float));
    efx_anim_channel *ch = calloc(1, sizeof(efx_anim_channel));
    rig->clips = calloc(1, sizeof(efx_animation_clip));
    if (!times || !vals || !ch || !rig->clips) {
        free(times);
        free(vals);
        free(ch);
        efx_rig_free(rig);
        return NULL;
    }
    times[0] = 0.0f;
    vals[0] = 0;
    vals[1] = 1;
    vals[2] = 0;
    ch->target_node = 0;
    ch->path = EFX_ANIM_PATH_TRANSLATION;
    ch->interpolation = EFX_ANIM_INTERP_LINEAR;
    ch->components = 3;
    ch->times_len = 1;
    ch->values_len = 3;
    ch->times = times;
    ch->values = vals;
    rig->clip_count = 1;
    rig->clips[0].name = malloc(5);
    memcpy(rig->clips[0].name, "move", 5);
    rig->clips[0].channel_count = 1;
    rig->clips[0].channels = ch;
    return rig;
}

static efx_meshdata *make_skinned_mesh(void) {
    static const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    static const uint32_t joints[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    static const float weights[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    static const uint32_t idx[3] = {0, 1, 2};
    efx_surface_src s;
    memset(&s, 0, sizeof(s));
    s.positions_len = 9;
    s.positions = pos;
    s.joints_len = 12;
    s.joints = joints;
    s.weights_len = 12;
    s.weights = weights;
    s.indices_len = 3;
    s.indices = idx;
    int err = 0;
    efx_meshdata *md = efx_meshdata_create(&s, 1, &err);
    if (!md) return NULL;
    efx_rig *rig = make_test_rig();
    if (!rig) {
        efx_meshdata_destroy(md);
        return NULL;
    }
    efx_meshdata_set_rig(md, rig);
    return md;
}

/* design D4: posed buffers exist only for skinned meshes */
static int mesh_skin_buffers(void) {
    install_mock_sink();
    efx_meshdata *md = make_skinned_mesh();
    if (!md) return fail("skinned fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("skinned mesh create");
    if (!efx_render_mesh_skinned(m)) return fail("skinned flag");
    if (!efx_render_mesh_posed(m, 0)) return fail("posed array");
    if (efx_render_mesh_posed(m, 5)) return fail("posed out of range");
    if (g_last_mesh_skinned_total != 1) return fail("gpu skinned surface flag");

    efx_meshdata *smd = make_two_surface_mesh();
    uint64_t sm = efx_render_mesh_create(smd);
    efx_meshdata_destroy(smd);
    if (!sm) return fail("static create");
    if (efx_render_mesh_skinned(sm)) return fail("static marked skinned");
    if (efx_render_mesh_posed(sm, 0)) return fail("static posed array");
    if (g_last_mesh_skinned_total != 0) return fail("static gpu flag");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* design D4/D5: posing writes only the posed array; bind data is retained */
static int mesh_pose_repose(void) {
    install_mock_sink();
    efx_meshdata *md = make_skinned_mesh();
    if (!md) return fail("skinned fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("create");
    const float *bind = efx_render_mesh_posed(m, 0);
    if (!bind || !feq(bind[1], 0.0f)) return fail("initial bind copy");

    uint32_t rev0 = efx_render_mesh_pose_revision(m);
    efx_pose_sample s = {0, 0.0f, 1.0f};
    if (efx_render_mesh_pose(m, &s, 1) != EFX_RENDER_OK) return fail("pose");
    const float *posed = efx_render_mesh_posed(m, 0);
    if (!feq(posed[1], 1.0f)) return fail("posed vertex");
    if (efx_render_mesh_pose_revision(m) == rev0) return fail("revision bumped");
    /* an empty pose returns to the retained bind pose */
    if (efx_render_mesh_pose(m, NULL, 0) != EFX_RENDER_OK) return fail("repose");
    posed = efx_render_mesh_posed(m, 0);
    if (!feq(posed[1], 0.0f)) return fail("bind retained");

    /* rig-less mesh rejects posing and skinned drawing */
    efx_meshdata *smd = make_two_surface_mesh();
    uint64_t sm = efx_render_mesh_create(smd);
    efx_meshdata_destroy(smd);
    if (efx_render_mesh_pose(sm, &s, 1) != EFX_RENDER_ERR_HANDLE)
        return fail("rig-less pose accepted");
    if (efx_render_mesh_skinned(sm)) return fail("rig-less marked skinned");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* design D4: the skinned flag is snapshotted per record and validated */
static int mesh_skinned_flag(void) {
    install_mock_sink();
    efx_meshdata *md = make_skinned_mesh();
    if (!md) return fail("skinned fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    efx_meshdata *smd = make_two_surface_mesh();
    uint64_t sm = efx_render_mesh_create(smd);
    efx_meshdata_destroy(smd);

    if (efx_render_mesh(sm, NULL, NULL, 1, 1, 0) != EFX_RENDER_ERR_RIG)
        return fail("static skinned draw accepted");
    int count = 0;
    efx_render_records(&count);
    if (count != 0) return fail("rejected draw recorded");

    if (efx_render_mesh(m, NULL, NULL, 1, 1, 0) != EFX_RENDER_OK)
        return fail("skinned draw");
    if (efx_render_mesh(m, NULL, NULL, 0, 1, 0) != EFX_RENDER_OK)
        return fail("bind draw");
    const efx_record *recs = efx_render_records(&count);
    if (count != 2) return fail("record count");
    if (recs[0].u.mesh.skinned != 1 || recs[1].u.mesh.skinned != 0)
        return fail("skinned record flag");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* F15: joint/skin matrix queries and library slots */
static int mesh_rig_queries(void) {
    install_mock_sink();
    efx_meshdata *md = make_skinned_mesh();
    if (!md) return fail("skinned fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("create");
    if (efx_render_mesh_joint_count(m) != 1) return fail("joint count");
    const char *jn = efx_render_mesh_joint_name(m, 0);
    if (!jn || strcmp(jn, "Root") != 0) return fail("joint name");
    if (efx_render_mesh_find_joint(m, "Root") != 0) return fail("find joint");
    if (efx_render_mesh_find_joint(m, "nope") != -1) return fail("unknown joint");

    float mat[16];
    if (efx_render_mesh_joint_matrix(m, 0, mat) != EFX_RENDER_OK)
        return fail("bind joint matrix");
    if (!feq(mat[12], 0) || !feq(mat[13], 0) || !feq(mat[15], 1))
        return fail("bind joint value");
    if (efx_render_mesh_skin_matrix(m, 0, mat) != EFX_RENDER_OK)
        return fail("bind skin matrix");
    if (!feq(mat[0], 1) || !feq(mat[5], 1) || !feq(mat[13], 0))
        return fail("bind skin identity");

    efx_pose_sample s = {0, 0.0f, 1.0f};
    if (efx_render_mesh_pose(m, &s, 1) != EFX_RENDER_OK) return fail("pose");
    if (efx_render_mesh_joint_matrix(m, 0, mat) != EFX_RENDER_OK)
        return fail("posed joint matrix");
    if (!feq(mat[13], 1.0f)) return fail("posed joint translation");
    if (efx_render_mesh_skin_matrix(m, 0, mat) != EFX_RENDER_OK)
        return fail("posed skin matrix");
    if (!feq(mat[13], 1.0f)) return fail("posed skin translation");

    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int mesh_library_slots(void) {
    install_mock_sink();
    efx_meshdata *md = make_skinned_mesh();
    if (!md) return fail("skinned fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    if (!m) return fail("create");

    static float times[1] = {0.0f};
    static float values[3] = {0.0f, 2.0f, 0.0f};
    efx_anim_lib_channel ch;
    memset(&ch, 0, sizeof(ch));
    ch.target_name = (char *)"Root";
    ch.path = EFX_ANIM_PATH_TRANSLATION;
    ch.interpolation = EFX_ANIM_INTERP_LINEAR;
    ch.components = 3;
    ch.times_len = 1;
    ch.values_len = 3;
    ch.times = times;
    ch.values = values;
    efx_anim_lib_clip clip;
    memset(&clip, 0, sizeof(clip));
    clip.name = (char *)"hop";
    clip.channel_count = 1;
    clip.channels = &ch;
    efx_animation_library lib;
    memset(&lib, 0, sizeof(lib));
    lib.clip_count = 1;
    lib.clips = &clip;

    if (efx_render_mesh_set_animation_library(m, &lib, "loco") !=
        EFX_RENDER_OK)
        return fail("set named library");
    if (efx_render_mesh_library_count(m) != 2) return fail("slot count");
    if (!efx_render_mesh_library_name(m, 1) ||
        strcmp(efx_render_mesh_library_name(m, 1), "loco") != 0)
        return fail("named slot name");
    if (efx_render_mesh_resolve_clip(m, "loco/hop") < 0)
        return fail("resolve named clip");
    if (efx_render_mesh_resolve_clip(m, "hop") >= 0)
        return fail("named clip leaked into default");

    efx_pose_sample s = {0, 0.0f, 1.0f};
    s.clip = efx_render_mesh_resolve_clip(m, "loco/hop");
    if (efx_render_mesh_pose(m, &s, 1) != EFX_RENDER_OK)
        return fail("pose named clip");
    float mat[16];
    if (efx_render_mesh_skin_matrix(m, 0, mat) != EFX_RENDER_OK)
        return fail("skin matrix after library pose");
    if (!feq(mat[13], 2.0f)) return fail("library pose value");

    /* default replacement removes the imported clip, named slot survives */
    if (efx_render_mesh_set_animation_library(m, &lib, "") != EFX_RENDER_OK)
        return fail("set default library");
    if (efx_render_mesh_default_clip_count(m) != 1)
        return fail("default library count");
    if (efx_render_mesh_resolve_clip(m, "hop") < 0)
        return fail("default clip missing");
    if (efx_render_mesh_library_count(m) != 2)
        return fail("named slot lost");
    if (efx_render_mesh_remove_animation_library(m, "loco") != EFX_RENDER_OK)
        return fail("remove named slot");
    if (efx_render_mesh_library_count(m) != 1)
        return fail("slot not removed");

    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* design D4: destruction releases the posed buffer and later use throws */
static int mesh_skin_lifecycle(void) {    install_mock_sink();
    efx_meshdata *md = make_skinned_mesh();
    if (!md) return fail("skinned fixture");
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    efx_pose_sample s = {0, 0.0f, 1.0f};
    if (efx_render_mesh_pose(m, &s, 1) != EFX_RENDER_OK) return fail("pose");
    if (efx_render_mesh_destroy(m) != EFX_RENDER_OK) return fail("destroy");
    if (efx_render_mesh_alive(m)) return fail("alive after destroy");
    if (efx_render_mesh_posed(m, 0) != NULL) return fail("posed after destroy");
    if (efx_render_mesh_pose(m, &s, 1) != EFX_RENDER_ERR_HANDLE)
        return fail("pose after destroy");
    efx_render_end_frame();
    if (g_mesh_destroyed != 1) return fail("native not released");
    efx_render_shutdown();
    return 0;
}

/* ---------------------------------------------------- F11 particles/billboards */

static uint64_t make_test_texture(void) {
    static const uint8_t px[16] = {255, 0, 0, 255, 0, 255, 0, 255,
                                   0, 0, 255, 255, 255, 255, 255, 255};
    return efx_render_texture_create(2, 2, px, EFX_TEX_WRAP_CLAMP,
                                     EFX_FILTER_NEAREST, 0, 0, EFX_TEX_FORMAT_RGBA8);
}

static void base_config(efx_particle_config *c, uint64_t tex) {
    memset(c, 0, sizeof(*c));
    c->texture = tex;
    c->max = 64;
    c->space = EFX_SPACE_WORLD;
    c->facing = EFX_FACING_VIEW;
    c->blend = EFX_BLEND_ALPHA;
    c->normal[1] = 1.0f;
    c->life_min = c->life_max = 1.0f;
    c->emitter_lifetime = -1.0f;
    c->direction[1] = 1.0f;
    c->size_count = 1;
    c->sizes[0] = 1.0f;
    c->color_count = 1;
    c->colors[0][0] = c->colors[0][1] = c->colors[0][2] = c->colors[0][3] = 1.0f;
    c->insert_mode = EFX_INSERT_TOP;
    c->speed_scale = 1.0f;
    c->shape = EFX_SHAPE_POINT;
}

static int billboard_basis(void) {
    efx_camera3d cam = {{0, 0, 5}, {0, 0, 0}, 60, 0.1f, 100};
    float r[3], u[3];
    efx_render_billboard_basis(&cam, EFX_FACING_VIEW, NULL, r, u);
    if (!feq(r[0], 1) || !feq(r[1], 0) || !feq(r[2], 0)) return fail("view right");
    if (!feq(u[0], 0) || !feq(u[1], 1) || !feq(u[2], 0)) return fail("view up");
    efx_render_billboard_basis(&cam, EFX_FACING_Y, NULL, r, u);
    if (!feq(u[0], 0) || !feq(u[1], 1) || !feq(u[2], 0)) return fail("y up");
    if (fabsf(r[1]) > 0.001f) return fail("y right horizontal");
    float n[3] = {0, 1, 0};
    efx_render_billboard_basis(&cam, EFX_FACING_PLANE, n, r, u);
    /* plane basis must span the plane: cross(right, up) == normal */
    float cx = r[1] * u[2] - r[2] * u[1];
    float cy = r[2] * u[0] - r[0] * u[2];
    float cz = r[0] * u[1] - r[1] * u[0];
    if (!feq(cx, 0) || !feq(cy, 1) || !feq(cz, 0)) return fail("plane normal");
    return 0;
}

static int particle_config_validation(void) {
    install_mock_sink();
    uint64_t tex = make_test_texture();
    efx_particle_config c;
    int err = 0;
    base_config(&c, tex);
    uint64_t h = efx_render_particles_create(&c, &err);
    if (!h || err != EFX_RENDER_OK) return fail("valid config rejected");
    if (efx_render_particles_count(h) != 0) return fail("fresh count");
    /* a live system retains its texture (ADR 0027 mechanism) */
    if (efx_render_texture_ref_count(tex) != 1) return fail("texture not retained");
    efx_render_particles_destroy(h);
    efx_render_end_frame();
    if (efx_render_texture_ref_count(tex) != 0) return fail("texture not released");

    base_config(&c, 0);
    if (efx_render_particles_create(&c, &err) != 0 || err == EFX_RENDER_OK)
        return fail("missing texture accepted");
    base_config(&c, tex);
    c.max = 0;
    if (efx_render_particles_create(&c, &err) != 0) return fail("max 0 accepted");
    base_config(&c, tex);
    c.space = EFX_SPACE_SCREEN;
    c.facing = EFX_FACING_PLANE;
    if (efx_render_particles_create(&c, &err) != 0)
        return fail("screen+plane accepted");
    base_config(&c, tex);
    c.size_count = 9;
    if (efx_render_particles_create(&c, &err) != 0) return fail("size count");
    base_config(&c, tex);
    c.size_variation = 2.0f;
    if (efx_render_particles_create(&c, &err) != 0) return fail("size var");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int particle_emit_step(void) {
    install_mock_sink();
    uint64_t tex = make_test_texture();
    efx_particle_config c;
    base_config(&c, tex);
    int err = 0;
    uint64_t h = efx_render_particles_create(&c, &err);
    if (!h) return fail("create");
    if (efx_render_particles_emit(h, 10) != EFX_RENDER_OK) return fail("emit");
    if (efx_render_particles_count(h) != 10) return fail("emit count");

    /* deterministic: a twin system steps identically */
    efx_particle_config c2;
    base_config(&c2, tex);
    uint64_t h2 = efx_render_particles_create(&c2, &err);
    efx_render_particles_emit(h2, 10);
    efx_render_particles_step(0.1f);
    int n1 = 0, n2 = 0;
    const efx_particle_view *v1 = efx_render_particles_views(h, &n1);
    const efx_particle_view *v2 = efx_render_particles_views(h2, &n2);
    if (n1 != n2) return fail("determinism count");
    for (int i = 0; i < n1; i++) {
        if (!feq(v1[i].pos[0], v2[i].pos[0]) ||
            !feq(v1[i].pos[1], v2[i].pos[1])) {
            return fail("determinism position");
        }
    }

    /* gravity moves particles down */
    efx_render_particles_reset(h);
    base_config(&c, tex);
    c.gravity[1] = -10.0f;
    c.life_min = c.life_max = 10.0f;
    if (efx_render_particles_set(h, &c) != EFX_RENDER_OK) return fail("set");
    efx_render_particles_emit(h, 1);
    efx_render_particles_step(0.5f);
    const efx_particle_view *v = efx_render_particles_views(h, &n1);
    if (n1 != 1 || !(v[0].pos[1] < -0.5f)) return fail("gravity");

    /* lifetime retirement */
    c.life_min = c.life_max = 0.1f;
    c.gravity[1] = 0.0f;
    efx_render_particles_set(h, &c);
    efx_render_particles_reset(h);
    efx_render_particles_emit(h, 5);
    efx_render_particles_step(0.2f);
    if (efx_render_particles_count(h) != 0) return fail("lifetime retire");

    /* pause suspends aging; reset clears */
    c.life_min = c.life_max = 5.0f;
    efx_render_particles_set(h, &c);
    /* an invalid set leaves the configuration unchanged (atomic) */
    efx_particle_config bad;
    base_config(&bad, tex);
    bad.max = 0;
    if (efx_render_particles_set(h, &bad) == EFX_RENDER_OK)
        return fail("invalid set accepted");
    if (!feq(efx_render_particles_speed_scale(h), 1.0f))
        return fail("config changed after failed set");
    efx_render_particles_emit(h, 3);
    efx_render_particles_pause(h);
    efx_render_particles_step(1.0f);
    if (efx_render_particles_count(h) != 3) return fail("pause");
    efx_render_particles_start(h);
    efx_render_particles_reset(h);
    if (efx_render_particles_count(h) != 0) return fail("reset");

    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int particle_interpolation(void) {
    install_mock_sink();
    uint64_t tex = make_test_texture();
    efx_particle_config c;
    base_config(&c, tex);
    c.life_min = c.life_max = 10.0f;
    c.size_count = 2;
    c.sizes[0] = 1.0f;
    c.sizes[1] = 3.0f;
    c.color_count = 2;
    c.colors[0][0] = c.colors[0][1] = c.colors[0][2] = 1.0f;
    c.colors[0][3] = 1.0f;
    c.colors[1][0] = 1.0f;
    c.colors[1][1] = c.colors[1][2] = 0.0f;
    c.colors[1][3] = 0.0f;
    int err = 0;
    uint64_t h = efx_render_particles_create(&c, &err);
    efx_render_particles_emit(h, 1);
    int n = 0;
    const efx_particle_view *v = efx_render_particles_views(h, &n);
    if (n != 1 || !feq(v[0].size, 1.0f) || !feq(v[0].color[0], 1.0f))
        return fail("t=0 interpolation");
    efx_render_particles_step(5.0f);
    v = efx_render_particles_views(h, &n);
    if (n != 1 || !feq(v[0].size, 2.0f) || !feq(v[0].color[0], 1.0f) ||
        !feq(v[0].color[1], 0.5f)) {
        return fail("t=0.5 interpolation");
    }
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int billboard_record_fields(void) {
    install_mock_sink();
    uint64_t tex = make_test_texture();
    efx_camera3d cam = {{0, 2, 5}, {0, 0, 0}, 60, 0.1f, 100};
    efx_render_set_camera3d(&cam);
    efx_render_set_blend(EFX_BLEND_ADDITIVE);
    float pos[3] = {1, 2, 3};
    float color[4] = {0.5f, 0.25f, 0.1f, 0.8f};
    float src[4] = {0, 0, 1, 1};
    if (efx_render_billboard(tex, pos, 2.0f, 3.0f, color, 45.0f, EFX_FACING_Y,
                             NULL, 1, src, 1, EFX_BLEND_INHERIT, 0) != EFX_RENDER_OK) {
        return fail("billboard record");
    }
    int count = 0;
    const efx_record *recs = efx_render_records(&count);
    if (count != 1 || recs[0].type != EFX_RECORD_BILLBOARD)
        return fail("billboard record type");
    const efx_billboard_record *b = &recs[0].u.billboard;
    if (!feq(b->pos[0], 1) || !feq(b->pos[2], 3)) return fail("billboard pos");
    if (!feq(b->w, 2) || !feq(b->h, 3)) return fail("billboard size");
    if (b->facing != EFX_FACING_Y || b->depth_test != 1 ||
        b->blend != EFX_BLEND_ADDITIVE)
        return fail("billboard flags");
    if (!feq(b->color[1], 0.25f)) return fail("billboard color");
    if (!feq(b->tw, 2) || !feq(b->sh, 1)) return fail("billboard src");
    /* invalid size rejected */
    if (efx_render_billboard(tex, pos, 0.0f, 1.0f, NULL, 0, EFX_FACING_VIEW,
                             NULL, 1, NULL, 0, EFX_BLEND_INHERIT, 0) == EFX_RENDER_OK)
        return fail("billboard zero size accepted");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int billboard_batching(void) {
    install_mock_sink();
    uint8_t px[4] = {255, 255, 255, 255};
    uint64_t t1 = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    uint64_t t2 = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    efx_camera3d cam = {{0, 2, 5}, {0, 0, 0}, 60, 0.1f, 100};
    efx_render_set_camera3d(&cam);
    float pos[3] = {0, 0, 0};

    /* empty frame: no runs */
    int n = 0;
    efx_render_billboard_runs(&n);
    if (n != 0) return fail("empty frame runs");

    /* single record: one run */
    if (efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                             NULL, 0, EFX_BLEND_INHERIT, 0) != EFX_RENDER_OK)
        return fail("billboard 1");
    const efx_billboard_run *runs = efx_render_billboard_runs(&n);
    if (n != 1 || runs[0].start != 0 || runs[0].count != 1 ||
        runs[0].texture != t1 || runs[0].blend != EFX_BLEND_ALPHA ||
        runs[0].depth_test != 1)
        return fail("single run");

    /* record-adjacent same-state records coalesce */
    if (efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                             NULL, 0, EFX_BLEND_INHERIT, 0) != EFX_RENDER_OK ||
        efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                             NULL, 0, EFX_BLEND_INHERIT, 0) != EFX_RENDER_OK)
        return fail("billboards 2-3");
    runs = efx_render_billboard_runs(&n);
    if (n != 1 || runs[0].count != 3) return fail("adjacent coalesce");

    /* texture difference splits */
    if (efx_render_billboard(t2, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                             NULL, 0, EFX_BLEND_INHERIT, 0) != EFX_RENDER_OK)
        return fail("billboard 4");
    runs = efx_render_billboard_runs(&n);
    if (n != 2 || runs[1].texture != t2 || runs[1].start != 3)
        return fail("texture split");

    /* blend difference splits */
    if (efx_render_billboard(t2, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                             NULL, 0, EFX_BLEND_ADDITIVE, 0) != EFX_RENDER_OK)
        return fail("billboard 5");
    runs = efx_render_billboard_runs(&n);
    if (n != 3 || runs[2].blend != EFX_BLEND_ADDITIVE)
        return fail("blend split");

    /* depth-test difference splits */
    if (efx_render_billboard(t2, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 0,
                             NULL, 0, EFX_BLEND_ADDITIVE, 0) != EFX_RENDER_OK)
        return fail("billboard 6");
    runs = efx_render_billboard_runs(&n);
    if (n != 4 || runs[3].depth_test != 0)
        return fail("depth_test split");
    efx_render_begin_frame();

    /* an intervening quad record breaks the run even though everything
       else matches (A quad B: two runs) */
    efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    efx_render_quad(0, 0, 4, 4, t1, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    runs = efx_render_billboard_runs(&n);
    if (n != 2 || runs[0].start != 0 || runs[1].start != 2 ||
        runs[0].count != 1 || runs[1].count != 1)
        return fail("quad break");
    efx_render_begin_frame();

    /* a target switch breaks the run (records land in different segments) */
    uint64_t rt = efx_render_target_create(64, 64);
    if (!rt) return fail("target create");
    efx_render_begin_target(rt);
    efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    efx_render_end_target();
    efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    runs = efx_render_billboard_runs(&n);
    if (n != 2) return fail("target break");
    efx_render_begin_frame();

    /* a mesh record breaks the run */
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t mesh = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    efx_render_mesh(mesh, NULL, NULL, 0, 1, 0);
    efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    runs = efx_render_billboard_runs(&n);
    if (n != 2) return fail("mesh break");
    efx_render_begin_frame();

    /* a particle record breaks the run */
    efx_particle_config pc;
    memset(&pc, 0, sizeof(pc));
    pc.texture = t1;
    pc.max = 8;
    pc.space = EFX_SPACE_WORLD;
    pc.facing = EFX_FACING_VIEW;
    pc.blend = EFX_BLEND_INHERIT;
    pc.life_min = 1;
    pc.life_max = 1;
    pc.emitter_lifetime = -1;
    pc.speed_scale = 1;
    pc.size_count = 1;
    pc.sizes[0] = 1;
    pc.color_count = 1;
    pc.colors[0][0] = pc.colors[0][1] = pc.colors[0][2] = pc.colors[0][3] = 1;
    int err = 0;
    uint64_t psys = efx_render_particles_create(&pc, &err);
    if (!psys) return fail("particle create");
    efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    efx_render_particles_draw(psys);
    efx_render_billboard(t1, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    runs = efx_render_billboard_runs(&n);
    if (n != 2) return fail("particle break");
    efx_render_particles_destroy(psys);
    efx_render_mesh_destroy(mesh);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static void reset_mesh_run_state(void) {
    efx_camera3d cam;
    memset(&cam, 0, sizeof(cam));
    cam.pos[2] = 5.0f;
    cam.fov = 60.0f;
    cam.near_z = 0.1f;
    cam.far_z = 100.0f;
    efx_render_set_camera3d(&cam);
    for (int i = 0; i < EFX_MAX_POINT_LIGHTS; i++) {
        efx_render_set_point_light(i, NULL);
    }
    efx_render_set_directional_light(NULL);
    efx_render_set_fog(NULL);
    efx_render_set_blend(EFX_BLEND_ALPHA);
}

/* mesh playback instancing: consecutive compatible records coalesce; every
 * shared-state difference or intervening record splits; culled draws never
 * enter a run. Transform and tint are the only per-instance values. */
static int mesh_runs(void) {
    install_mock_sink();
    efx_meshdata *md = make_two_surface_mesh();
    uint64_t m = efx_render_mesh_create(md);
    efx_meshdata_destroy(md);
    efx_meshdata *md2 = make_two_surface_mesh();
    uint64_t m2 = efx_render_mesh_create(md2);
    efx_meshdata_destroy(md2);
    if (!m || !m2) return fail("mesh fixtures");

    float t_a[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float t_b[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 2, 0, 0, 1};
    float c_a[4] = {1, 0, 0, 1};
    float c_b[4] = {0, 1, 0, 1};
    int run_count = 0;
    int rec_count = 0;
    const efx_mesh_run *runs;

    /* transform-only and color-only differences coalesce; order is kept */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, t_a, c_a, 0, 1, 0);
    efx_render_mesh(m, t_b, c_b, 0, 1, 0);
    runs = efx_render_mesh_runs(&run_count);
    if (run_count != 1 || !runs) return fail("compatible run");
    if (runs[0].start != 0 || runs[0].count != 2)
        return fail("compatible run bounds");
    efx_render_records(&rec_count);
    if (rec_count != 2) return fail("run plan changed record count");
    const efx_record *recs = efx_render_records(&rec_count);
    if (!feq(recs[1].u.mesh.transform[12], 2) ||
        !feq(recs[1].u.mesh.color[1], 1))
        return fail("run lost per-record transform/tint");

    /* a run of one is not emitted */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    runs = efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("single record run");

    /* three compatible records form one run */
    efx_render_begin_frame();
    reset_mesh_run_state();
    for (int i = 0; i < 3; i++) efx_render_mesh(m, t_b, c_a, 0, 1, 0);
    runs = efx_render_mesh_runs(&run_count);
    if (run_count != 1 || runs[0].count != 3)
        return fail("three-record run");

    /* camera change splits */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_camera3d cam;
    memset(&cam, 0, sizeof(cam));
    cam.pos[2] = 8.0f;
    cam.fov = 50.0f;
    cam.near_z = 0.1f;
    cam.far_z = 100.0f;
    efx_render_set_camera3d(&cam);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("camera split");

    /* light change splits */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_point_light pl;
    memset(&pl, 0, sizeof(pl));
    pl.enabled = 1;
    pl.pos[0] = 2.0f;
    pl.color[0] = pl.color[1] = pl.color[2] = 1.0f;
    pl.range = 10.0f;
    efx_render_set_point_light(0, &pl);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("light split");

    /* fog change splits */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_fog fog;
    memset(&fog, 0, sizeof(fog));
    fog.enabled = 1;
    fog.mode = EFX_FOG_LINEAR;
    fog.near_z = 1.0f;
    fog.far_z = 20.0f;
    fog.color[0] = fog.color[1] = fog.color[2] = 1.0f;
    efx_render_set_fog(&fog);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("fog split");

    /* mesh handle change splits */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh(m2, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("mesh split");

    /* depth-write change splits */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh(m, NULL, NULL, 0, 0, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("depth-write split");

    /* skinned flag change splits */
    efx_meshdata *smd = make_skinned_mesh();
    uint64_t sm = smd ? efx_render_mesh_create(smd) : 0;
    if (smd) efx_meshdata_destroy(smd);
    if (!sm) return fail("skinned fixture");
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(sm, NULL, NULL, 0, 1, 0);
    efx_render_mesh(sm, NULL, NULL, 1, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("skinned split");

    /* two posed draws coalesce (all copies share the current pose) */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(sm, t_a, c_a, 1, 1, 0);
    efx_render_mesh(sm, t_b, c_b, 1, 1, 0);
    runs = efx_render_mesh_runs(&run_count);
    if (run_count != 1 || runs[0].count != 2)
        return fail("skinned run");

    /* frame blend change splits the resolved surface blend */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_set_blend(EFX_BLEND_ADDITIVE);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("blend split");

    /* material alpha-mode rebind splits the resolved surface route */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_material bm;
    efx_material_default(&bm);
    bm.alpha_mode = EFX_ALPHA_BLEND;
    if (efx_render_mesh_set_material(m, 0, &bm, 1) != EFX_RENDER_OK)
        return fail("alpha rebind");
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("alpha split");
    efx_material om;
    efx_material_default(&om);
    if (efx_render_mesh_set_material(m, 0, &om, 1) != EFX_RENDER_OK)
        return fail("alpha reset");

    /* blend routing still forms a run plan; playback keeps those surfaces
       in the per-record transparent pass (covered by the golden routing
       tests), so the plan itself is expected to group them */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh_set_material(m, 0, &bm, 1);
    efx_render_mesh(m, t_a, c_a, 0, 1, 0);
    efx_render_mesh(m, t_b, c_b, 0, 1, 0);
    runs = efx_render_mesh_runs(&run_count);
    if (run_count != 1 || runs[0].count != 2)
        return fail("blend run plan");
    efx_render_mesh_set_material(m, 0, &om, 1);

    /* an intervening quad splits */
    uint8_t px[4] = {255, 255, 255, 255};
    uint64_t tex = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT,
                                             EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    if (!tex) return fail("texture fixture");
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_quad(0, 0, 4, 4, tex, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("quad break");

    /* an intervening billboard splits */
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    float bpos[3] = {0, 0, 0};
    efx_render_billboard(tex, bpos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 0);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("billboard break");

    /* an intervening particle batch splits */
    efx_particle_config pc;
    memset(&pc, 0, sizeof(pc));
    pc.texture = tex;
    pc.max = 8;
    pc.space = EFX_SPACE_WORLD;
    pc.facing = EFX_FACING_VIEW;
    pc.blend = EFX_BLEND_INHERIT;
    pc.life_min = 1;
    pc.life_max = 1;
    pc.emitter_lifetime = -1;
    pc.speed_scale = 1;
    pc.size_count = 1;
    pc.sizes[0] = 1;
    pc.color_count = 1;
    pc.colors[0][0] = pc.colors[0][1] = pc.colors[0][2] =
        pc.colors[0][3] = 1;
    int perr = 0;
    uint64_t psys = efx_render_particles_create(&pc, &perr);
    if (!psys) return fail("particle fixture");
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_particles_draw(psys);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("particle break");

    /* a target switch splits */
    uint64_t rt = efx_render_target_create(64, 64);
    if (!rt) return fail("target fixture");
    efx_render_begin_frame();
    reset_mesh_run_state();
    efx_render_begin_target(rt);
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_end_target();
    efx_render_mesh(m, NULL, NULL, 0, 1, 0);
    efx_render_mesh_runs(&run_count);
    if (run_count != 0) return fail("target break");

    /* culled draws record nothing and never enter a run; cull=0 records */
    cull_camera();
    uint64_t cm = make_origin_tri_mesh();
    if (!cm) return fail("cull fixture");
    float t_back[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 50, 1};
    efx_render_begin_frame();
    efx_render_mesh(cm, t_back, NULL, 0, 1, 1);
    efx_render_mesh_runs(&run_count);
    efx_render_records(&rec_count);
    if (run_count != 0 || rec_count != 0)
        return fail("culled draw entered a run");
    efx_render_mesh(cm, t_back, NULL, 0, 1, 0);
    efx_render_mesh(cm, t_back, NULL, 0, 1, 0);
    runs = efx_render_mesh_runs(&run_count);
    if (run_count != 1 || runs[0].count != 2)
        return fail("cull=0 run");

    efx_render_mesh_destroy(cm);
    efx_render_mesh_destroy(sm);
    efx_render_mesh_destroy(m2);
    efx_render_mesh_destroy(m);
    efx_render_texture_destroy(tex);
    efx_render_particles_destroy(psys);
    efx_render_target_destroy(rt);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int shape_rect_circle(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    float red[4] = {1, 0, 0, 1};
    int rc = efx_render_shape_rect(10, 20, 100, 40, red, 0, 1, 0, 0, 0,
                                   EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("rect rc");
    rc = efx_render_shape_circle(320, 240, 50, 32, NULL, 0, 1, 0, 0, 0,
                                 EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("circle rc");
    int n = 0;
    const efx_record *r = efx_render_records(&n);
    if (n != 2) return fail("shape record count");
    if (r[0].type != EFX_RECORD_TRIANGLES || r[1].type != EFX_RECORD_TRIANGLES)
        return fail("shape record type");
    if (r[0].u.triangles.vertex_count != 6) return fail("rect vertices");
    if (r[1].u.triangles.vertex_count != 32 * 3) return fail("circle vertices");
    if (!r[0].u.triangles.texture) return fail("shape texture");
    if (r[0].u.triangles.blend != EFX_BLEND_ALPHA) return fail("shape blend");
    if (!feq(r[0].u.triangles.frame_w, 640) ||
        !feq(r[0].u.triangles.frame_h, 480))
        return fail("shape frame");
    int vn = 0;
    const efx_shape_vertex *v = efx_render_shape_vertices(&vn);
    if (vn != 6 + 32 * 3) return fail("shape vertex count");
    if (!feq(v[0].x, 10) || !feq(v[0].y, 20) ||
        !feq(v[1].x, 110) || !feq(v[1].y, 20))
        return fail("rect corners");
    if (v[0].rgba != 0xFF0000FFu) return fail("rect color pack");
    if (!feq(v[6].x, 320) || !feq(v[6].y, 240) ||
        !feq(v[7].x, 370) || !feq(v[7].y, 240))
        return fail("circle fan");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static float poly_area(const float *pts, int n) {
    float a = 0;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        a += pts[i * 2] * pts[j * 2 + 1] - pts[j * 2] * pts[i * 2 + 1];
    }
    return fabsf(a) * 0.5f;
}

static float tri_area_sum(const efx_shape_vertex *v, int count) {
    float a = 0;
    for (int i = 0; i + 2 < count; i += 3) {
        float x0 = v[i].x, y0 = v[i].y;
        float x1 = v[i + 1].x, y1 = v[i + 1].y;
        float x2 = v[i + 2].x, y2 = v[i + 2].y;
        a += fabsf((x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0)) * 0.5f;
    }
    return a;
}

static int shape_polygon(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    float pts[8] = {0, 0, 100, 0, 30, 30, 0, 100};
    float cw[8];
    for (int i = 0; i < 4; i++) {
        cw[i * 2] = pts[(3 - i) * 2];
        cw[i * 2 + 1] = pts[(3 - i) * 2 + 1];
    }
    efx_render_begin_frame();
    int rc = efx_render_shape_polygon(pts, 4, NULL, 0, 1, 0, 0, 0,
                                      EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("poly rc");
    rc = efx_render_shape_polygon(cw, 4, NULL, 0, 1, 0, 0, 0,
                                  EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("cw poly rc");
    /* consecutive duplicate + repeated closing point are dropped */
    float dup[10] = {0, 0, 0, 0, 100, 0, 30, 30, 0, 100};
    rc = efx_render_shape_polygon(dup, 5, NULL, 0, 1, 0, 0, 0,
                                  EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("dup poly rc");
    /* collinear vertices are redundant and are removed before ear clipping */
    float collinear[10] = {0, 0, 50, 0, 100, 0, 100, 100, 0, 100};
    rc = efx_render_shape_polygon(collinear, 5, NULL, 0, 1, 0, 0, 0,
                                  EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("collinear poly rc");
    /* a redundant point on the closing diagonal must not defeat ear clipping */
    float tri_mid[8] = {0, 0, 100, 0, 100, 100, 50, 50};
    rc = efx_render_shape_polygon(tri_mid, 4, NULL, 0, 1, 0, 0, 0,
                                  EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("midpoint poly rc");
    /* zero-area collinear input is a no-op */
    float line[6] = {0, 0, 10, 0, 20, 0};
    rc = efx_render_shape_polygon(line, 3, NULL, 0, 1, 0, 0, 0,
                                  EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("zero-area poly rc");
    int n = 0;
    efx_render_records(&n);
    if (n != 5) return fail("poly record count");
    int vn = 0;
    const efx_shape_vertex *v = efx_render_shape_vertices(&vn);
    if (vn != 4 * 6 + 3) return fail("poly vertex count");
    float want = poly_area(pts, 4);
    for (int i = 0; i < 3; i++) {
        if (fabsf(tri_area_sum(&v[i * 6], 6) - want) > 0.01f)
            return fail("poly triangulation area");
    }
    if (fabsf(tri_area_sum(&v[24], 3) - 5000.0f) > 0.01f)
        return fail("midpoint triangle area");
    /* point cap is rejected before reading geometry */
    float *big = malloc(4097u * 2u * sizeof(float));
    if (!big) return fail("big alloc");
    rc = efx_render_shape_polygon(big, 4097, NULL, 0, 1, 0, 0, 0,
                                  EFX_BLEND_INHERIT);
    free(big);
    if (rc != EFX_RENDER_ERR_ARG) return fail("poly point cap");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int shape_transform_snapshot(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_camera2d cam1 = {640, 480, 320, 240, 2, 0};
    efx_render_set_camera(&cam1);
    efx_render_begin_frame();
    int rc = efx_render_shape_rect(10, 20, 40, 20, NULL, 90, 2, 0, 0, 0,
                                   EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("transform rect");
    efx_camera2d cam2 = {640, 480, 100, 100, 1, 0};
    efx_render_set_camera(&cam2);
    rc = efx_render_shape_rect(10, 20, 40, 20, NULL, 0, 1, 0, 0, 0,
                               EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("snapshot rect");
    int vn = 0;
    const efx_shape_vertex *v = efx_render_shape_vertices(&vn);
    efx_affine view1 = efx_camera_matrix(&cam1, 640, 480);
    efx_affine model1 = efx_quad_matrix(10, 20, 20, 10, 90, 2);
    efx_affine v1 = efx_affine_mul(view1, model1);
    if (!feq(v[0].x, v1.tx) || !feq(v[0].y, v1.ty))
        return fail("transform origin");
    /* first vertex is the local top-left transformed by the model + camera */
    efx_affine view2 = efx_camera_matrix(&cam2, 640, 480);
    if (!feq(v[6].x, view2.a * 10 + view2.c * 20 + view2.tx) ||
        !feq(v[6].y, view2.b * 10 + view2.d * 20 + view2.ty))
        return fail("camera snapshot");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int shape_batching(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    uint8_t px[4] = {255, 255, 255, 255};
    uint64_t tex = efx_render_texture_create(4, 4, px, EFX_TEX_WRAP_REPEAT,
                                             EFX_FILTER_LINEAR, 0, 0, EFX_TEX_FORMAT_RGBA8);
    efx_render_begin_frame();
    /* white quad + shape + white quad -> one run */
    efx_render_quad(0, 0, 4, 4, 0, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    efx_render_shape_rect(5, 0, 4, 4, NULL, 0, 1, 0, 0, 0,
                          EFX_BLEND_INHERIT);
    efx_render_quad(10, 0, 4, 4, 0, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    int run_count = 0;
    const efx_draw_run *runs = efx_render_runs(&run_count);
    if (run_count != 1 || runs[0].count != 3) return fail("white merge");
    if (runs[0].texture == 0) return fail("white texture handle");
    /* a real texture quad breaks the run around a shape */
    efx_render_begin_frame();
    efx_render_quad(0, 0, 4, 4, 0, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    efx_render_shape_rect(5, 0, 4, 4, NULL, 0, 1, 0, 0, 0,
                          EFX_BLEND_INHERIT);
    efx_render_quad(10, 0, 4, 4, tex, NULL, 0, 1, NULL, 0, 2, 2,
                    EFX_BLEND_INHERIT, 0);
    efx_render_shape_rect(15, 0, 4, 4, NULL, 0, 1, 0, 0, 0,
                          EFX_BLEND_INHERIT);
    runs = efx_render_runs(&run_count);
    if (run_count != 3) return fail("texture break");
    if (runs[0].count != 2 || runs[1].count != 1 || runs[2].count != 1)
        return fail("texture break counts");
    efx_render_texture_destroy(tex);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int shape_budget(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    int pushed = 0;
    for (;;) {
        int rc = efx_render_shape_rect(0, 0, 1, 1, NULL, 0, 1, 0, 0, 0,
                                       EFX_BLEND_INHERIT);
        if (rc == EFX_RENDER_ERR_BUDGET) break;
        if (rc != EFX_RENDER_OK) return fail("shape budget rc");
        pushed++;
        if (pushed > 1000000) return fail("shape budget never reached");
    }
    size_t unit = sizeof(efx_record) + 6 * sizeof(efx_shape_vertex);
    size_t max_shapes = EFX_RENDER_RECORD_BUDGET_BYTES / unit;
    if ((size_t)pushed != max_shapes) return fail("shape budget capacity");
    int vn = 0;
    efx_render_shape_vertices(&vn);
    if (vn != pushed * 6) return fail("shape budget vertices");
    efx_render_begin_frame();
    efx_render_records(&pushed);
    efx_render_shape_vertices(&vn);
    if (pushed != 0 || vn != 0) return fail("shape budget rewind");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int shape_target_sinkless(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    uint64_t rt = efx_render_target_create(64, 64);
    if (!rt) return fail("target fixture");
    efx_render_begin_frame();
    if (efx_render_begin_target(rt) != EFX_RENDER_OK) return fail("begin");
    if (efx_render_shape_rect(0, 0, 10, 10, NULL, 0, 1, 0, 0, 0,
                              EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("target shape rc");
    if (efx_render_end_target() != EFX_RENDER_OK) return fail("end");
    int n = 0;
    const efx_record *r = efx_render_records(&n);
    if (n != 3) return fail("target record count");
    if (r[1].type != EFX_RECORD_TRIANGLES || r[1].target != rt)
        return fail("shape target tag");
    if (!feq(r[1].u.triangles.frame_w, 64) ||
        !feq(r[1].u.triangles.frame_h, 64))
        return fail("shape target frame");
    efx_render_end_frame();
    efx_render_shutdown();

    /* no sink: the shape still records with the CPU-only white texture */
    efx_render_install_sink(NULL);
    efx_render_reset_state();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    if (efx_render_shape_rect(0, 0, 10, 10, NULL, 0, 1, 0, 0, 0,
                              EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("sinkless shape rc");
    efx_render_records(&n);
    if (n != 1) return fail("sinkless shape record");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* ------------------------------------------------- 2D shape line mode (tier 2) */

static const efx_shape_vertex *shape_pool_at(int *count) {
    return efx_render_shape_vertices(count);
}

static float max_radius_near(const efx_shape_vertex *v, int count, float cx,
                             float cy, float maxd) {
    float best = 0.0f;
    for (int i = 0; i < count; i++) {
        float dx = v[i].x - cx;
        float dy = v[i].y - cy;
        float d2 = dx * dx + dy * dy;
        if (d2 <= maxd * maxd) {
            float d = sqrtf(d2);
            if (d > best) best = d;
        }
    }
    return best;
}

/* unit direction of the outer miter bisector at the middle vertex of a
 * three-point V path (the side that bevels when the limit is exceeded) */
static void outer_bisector(const float *pts, float *ux, float *uy) {
    float d0x = pts[2] - pts[0], d0y = pts[3] - pts[1];
    float d1x = pts[4] - pts[2], d1y = pts[5] - pts[3];
    float l0 = sqrtf(d0x * d0x + d0y * d0y);
    float l1 = sqrtf(d1x * d1x + d1y * d1y);
    d0x /= l0;
    d0y /= l0;
    d1x /= l1;
    d1y /= l1;
    float n0x = d0y, n0y = -d0x;
    float n1x = d1y, n1y = -d1x;
    float cross = d1x * d0y - d0x * d1y;
    float sign = cross > 0.0f ? -1.0f : 1.0f;
    float ax = (n0x + n1x) * 0.5f * sign;
    float ay = (n0y + n1y) * 0.5f * sign;
    float len = sqrtf(ax * ax + ay * ay);
    *ux = ax / len;
    *uy = ay / len;
}

static float max_outer_radius_near(const efx_shape_vertex *v, int count,
                                   float cx, float cy, float maxd, float ux,
                                   float uy) {
    float best = 0.0f;
    for (int i = 0; i < count; i++) {
        float dx = v[i].x - cx;
        float dy = v[i].y - cy;
        float d2 = dx * dx + dy * dy;
        if (d2 > maxd * maxd || dx * ux + dy * uy < -0.001f) {
            continue;
        }
        float d = sqrtf(d2);
        if (d > best) best = d;
    }
    return best;
}

static void stroke_bounds(const efx_shape_vertex *v, int count, float *minx,
                          float *miny, float *maxx, float *maxy) {
    *minx = *maxx = v[0].x;
    *miny = *maxy = v[0].y;
    for (int i = 1; i < count; i++) {
        if (v[i].x < *minx) *minx = v[i].x;
        if (v[i].x > *maxx) *maxx = v[i].x;
        if (v[i].y < *miny) *miny = v[i].y;
        if (v[i].y > *maxy) *maxy = v[i].y;
    }
}

static int stroke_path_normalization(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    efx_stroke_style miter = {4.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                              EFX_STROKE_CAP_BUTT};
    float raw[6] = {0, 0, 100, 0, 100, 100};
    float dup[10] = {0, 0, 0, 0, 100, 0, 100, 0, 100, 100};
    int before = 0;
    shape_pool_at(&before);
    if (efx_render_shape_polyline(raw, 3, NULL, &miter,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("raw polyline");
    int after_raw = 0;
    shape_pool_at(&after_raw);
    if (efx_render_shape_polyline(dup, 5, NULL, &miter,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("dup polyline");
    int after_dup = 0;
    const efx_shape_vertex *v = shape_pool_at(&after_dup);
    if (after_raw <= before || after_dup <= after_raw)
        return fail("polyline vertices");
    if (after_raw - before != after_dup - after_raw)
        return fail("duplicate point count");
    if (memcmp(&v[before], &v[after_raw],
               (size_t)(after_raw - before) * sizeof(*v)) != 0)
        return fail("duplicate points changed geometry");

    /* closed paths normalize winding: clockwise and counter-clockwise produce
     * the same stroke stream */
    float ccw[8] = {0, 0, 100, 0, 100, 100, 0, 100};
    float cw[8] = {0, 0, 0, 100, 100, 100, 100, 0};
    int before_ccw = 0;
    shape_pool_at(&before_ccw);
    if (efx_render_shape_polygon_stroke(ccw, 4, NULL, 0, 1, 0, 0, 0, &miter,
                                        EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("ccw polygon stroke");
    int after_ccw = 0;
    shape_pool_at(&after_ccw);
    if (efx_render_shape_polygon_stroke(cw, 4, NULL, 0, 1, 0, 0, 0, &miter,
                                        EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("cw polygon stroke");
    int after_cw = 0;
    v = shape_pool_at(&after_cw);
    float ccw_area = tri_area_sum(&v[before_ccw], after_ccw - before_ccw);
    float cw_area = tri_area_sum(&v[after_ccw], after_cw - after_ccw);
    if (fabsf(ccw_area - cw_area) > 0.01f)
        return fail("winding changed area");
    float ax0, ay0, ax1, ay1, bx0, by0, bx1, by1;
    stroke_bounds(&v[before_ccw], after_ccw - before_ccw, &ax0, &ay0, &ax1,
                  &ay1);
    stroke_bounds(&v[after_ccw], after_cw - after_ccw, &bx0, &by0, &bx1, &by1);
    if (fabsf(ax0 - bx0) > 0.001f || fabsf(ay0 - by0) > 0.001f ||
        fabsf(ax1 - bx1) > 0.001f || fabsf(ay1 - by1) > 0.001f)
        return fail("winding changed bounds");

    /* collapsed paths are no-ops; malformed input is rejected */
    /* a repeated closing point on drawLine is a duplicate endpoint, not a
     * closed-path request: the open path is unchanged */
    float open3[6] = {0, 0, 100, 0, 100, 100};
    float open4[8] = {0, 0, 100, 0, 100, 100, 0, 0};
    int before_open = after_cw;
    if (efx_render_shape_polyline(open3, 3, NULL, &miter,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("open path");
    int after_open = 0;
    shape_pool_at(&after_open);
    if (efx_render_shape_polyline(open4, 4, NULL, &miter,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("repeated open endpoint");
    int after_open4 = 0;
    v = shape_pool_at(&after_open4);
    if (after_open - before_open != after_open4 - after_open)
        return fail("repeated endpoint count");
    if (memcmp(&v[before_open], &v[after_open],
               (size_t)(after_open - before_open) * sizeof(*v)) != 0)
        return fail("repeated endpoint changed line");

    int before_noop = after_open4;
    float same[4] = {5, 5, 5, 5};
    if (efx_render_shape_polyline(same, 2, NULL, &miter,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("collapsed line rc");
    float collinear[6] = {0, 0, 10, 0, 20, 0};
    if (efx_render_shape_polygon_stroke(collinear, 3, NULL, 0, 1, 0, 0, 0,
                                        &miter,
                                        EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("collapsed polygon rc");
    int after_noop = 0;
    shape_pool_at(&after_noop);
    if (after_noop != before_noop) return fail("collapsed path recorded");
    float one[2] = {1, 2};
    if (efx_render_shape_polyline(one, 1, NULL, &miter,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_ERR_ARG)
        return fail("one-point line accepted");
    float bad[4] = {0, 0, 10, INFINITY};
    if (efx_render_shape_polyline(bad, 2, NULL, &miter,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_ERR_ARG)
        return fail("non-finite line accepted");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int stroke_rect_area(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    efx_stroke_style s = {4.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                          EFX_STROKE_CAP_BUTT};
    int before = 0;
    shape_pool_at(&before);
    if (efx_render_shape_rect_stroke(10, 20, 100, 40, NULL, 0, 1, 0, 0, 0, &s,
                                     EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("rect stroke rc");
    int after = 0;
    const efx_shape_vertex *v = shape_pool_at(&after);
    int n = after - before;
    if (n <= 0) return fail("rect stroke vertices");
    int recs = 0;
    const efx_record *r = efx_render_records(&recs);
    if (recs != 1 || r[0].type != EFX_RECORD_TRIANGLES)
        return fail("rect stroke record");
    if (!feq(r[0].u.triangles.frame_w, 640) ||
        !feq(r[0].u.triangles.frame_h, 480))
        return fail("rect stroke frame");
    float minx, miny, maxx, maxy;
    stroke_bounds(&v[before], n, &minx, &miny, &maxx, &maxy);
    if (fabsf(minx - 8) > 0.001f || fabsf(miny - 18) > 0.001f ||
        fabsf(maxx - 112) > 0.001f || fabsf(maxy - 62) > 0.001f)
        return fail("rect stroke bounds");
    /* centered band on a closed rectangle: outer area - inner area */
    if (fabsf(tri_area_sum(&v[before], n) - 1120.0f) > 0.05f)
        return fail("rect stroke area");
    /* the default fill path is still exactly two triangles */
    before = after;
    if (efx_render_shape_rect(10, 20, 100, 40, NULL, 0, 1, 0, 0, 0,
                              EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("fill still works");
    v = shape_pool_at(&after);
    if (after - before != 6) return fail("fill vertex count changed");
    if (fabsf(tri_area_sum(&v[before], 6) - 4000.0f) > 0.01f)
        return fail("fill area changed");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int stroke_miter_limits(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    efx_stroke_style m4 = {4.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                           EFX_STROKE_CAP_BUTT};
    efx_stroke_style m10 = {4.0f, EFX_STROKE_JOIN_MITER, 10.0f,
                            EFX_STROKE_CAP_BUTT};
    efx_stroke_style bevel = {4.0f, EFX_STROKE_JOIN_BEVEL, 4.0f,
                              EFX_STROKE_CAP_BUTT};
    float v90[6] = {-100, 0, 0, 0, 0, 100};
    float v45[6] = {-100, 0, 0, 0, -70.710678f, 70.710678f};
    float v20[6] = {-100, 0, 0, 0, -93.969262f, 34.202014f};
    struct {
        const float *pts;
        const efx_stroke_style *s;
        float want;
    } rows[] = {
        {v90, &m4, 2.0f * 1.41421356f},  /* 90 deg, miter */
        {v45, &m4, 2.0f * 2.61312593f},  /* 45 deg, miter */
        {v20, &m4, 2.0f},                /* 20 deg, limit 4 bevels */
        {v20, &m10, 2.0f * 5.75877048f}, /* 20 deg, limit 10 miters */
        {v90, &bevel, 2.0f},             /* explicit bevel */
    };
    for (int i = 0; i < 5; i++) {
        int before = 0;
        shape_pool_at(&before);
        if (efx_render_shape_polyline(rows[i].pts, 3, NULL, rows[i].s,
                                      EFX_BLEND_INHERIT) != EFX_RENDER_OK)
            return fail("miter polyline rc");
        int after = 0;
        const efx_shape_vertex *v = shape_pool_at(&after);
        float ux, uy;
        outer_bisector(rows[i].pts, &ux, &uy);
        float got = max_outer_radius_near(&v[before], after - before, 0, 0,
                                          30.0f, ux, uy);
        if (fabsf(got - rows[i].want) > 0.01f) {
            fprintf(stderr, "miter row %d: got %f want %f\n", i, got,
                    rows[i].want);
            return fail("miter ratio geometry");
        }
        /* the same matrix of limits on a closed rectangle keeps every corner
         * sharp at the default limit */
    }
    int before = 0;
    shape_pool_at(&before);
    if (efx_render_shape_rect_stroke(0, 0, 100, 100, NULL, 0, 1, 0, 0, 0, &m4,
                                     EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("miter rectangle rc");
    int after = 0;
    const efx_shape_vertex *v = shape_pool_at(&after);
    float got = max_radius_near(&v[before], after - before, 100, 0, 20.0f);
    if (fabsf(got - 2.0f * 1.41421356f) > 0.01f)
        return fail("rect corner miter");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int stroke_caps(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    efx_stroke_style butt = {4.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                             EFX_STROKE_CAP_BUTT};
    efx_stroke_style square = {4.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                               EFX_STROKE_CAP_SQUARE};
    float line[4] = {10, 20, 110, 20};
    int before = 0;
    shape_pool_at(&before);
    if (efx_render_shape_polyline(line, 2, NULL, &butt,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("butt line rc");
    int after_butt = 0;
    const efx_shape_vertex *v = shape_pool_at(&after_butt);
    float minx, miny, maxx, maxy;
    stroke_bounds(&v[before], after_butt - before, &minx, &miny, &maxx, &maxy);
    if (fabsf(minx - 10) > 0.001f || fabsf(maxx - 110) > 0.001f ||
        fabsf(miny - 18) > 0.001f || fabsf(maxy - 22) > 0.001f)
        return fail("butt cap bounds");
    if (fabsf(tri_area_sum(&v[before], after_butt - before) - 400.0f) > 0.01f)
        return fail("butt cap area");
    int before_sq = after_butt;
    if (efx_render_shape_polyline(line, 2, NULL, &square,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("square line rc");
    int after_sq = 0;
    v = shape_pool_at(&after_sq);
    stroke_bounds(&v[before_sq], after_sq - before_sq, &minx, &miny, &maxx,
                  &maxy);
    if (fabsf(minx - 8) > 0.001f || fabsf(maxx - 112) > 0.001f)
        return fail("square cap bounds");
    if (fabsf(tri_area_sum(&v[before_sq], after_sq - before_sq) - 416.0f) >
        0.01f)
        return fail("square cap area");

    /* multi-point polyline: joins at the interior vertex, caps only at ends */
    float l[6] = {0, 0, 100, 0, 100, 100};
    float ldup[10] = {0, 0, 0, 0, 100, 0, 100, 0, 100, 100};
    int before_l = after_sq;
    if (efx_render_shape_polyline(l, 3, NULL, &butt,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("polyline rc");
    int after_l = 0;
    shape_pool_at(&after_l);
    if (fabsf(tri_area_sum(&v[before_l], after_l - before_l) - 800.0f) >
        0.05f)
        return fail("polyline area");
    int before_ldup = after_l;
    if (efx_render_shape_polyline(ldup, 5, NULL, &butt,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("duplicate polyline rc");
    int after_ldup = 0;
    v = shape_pool_at(&after_ldup);
    if (after_ldup - before_ldup != after_l - before_l)
        return fail("duplicate line count");
    if (memcmp(&v[before_l], &v[before_ldup],
               (size_t)(after_l - before_l) * sizeof(*v)) != 0)
        return fail("duplicate line geometry");

    /* width <= 0 is a no-op; malformed stroke settings are rejected */
    efx_stroke_style zero = {0.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                             EFX_STROKE_CAP_BUTT};
    int before_noop = after_ldup;
    if (efx_render_shape_polyline(line, 2, NULL, &zero,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("zero width rc");
    int after_noop = 0;
    shape_pool_at(&after_noop);
    if (after_noop != before_noop) return fail("zero width recorded");
    efx_stroke_style bad_join = {4.0f, 7, 4.0f, EFX_STROKE_CAP_BUTT};
    efx_stroke_style bad_cap = {4.0f, EFX_STROKE_JOIN_MITER, 4.0f, 7};
    efx_stroke_style bad_limit = {4.0f, EFX_STROKE_JOIN_MITER, 0.5f,
                                  EFX_STROKE_CAP_BUTT};
    if (efx_render_shape_polyline(line, 2, NULL, &bad_join,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_ERR_ARG)
        return fail("unknown join accepted");
    if (efx_render_shape_polyline(line, 2, NULL, &bad_cap,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_ERR_ARG)
        return fail("unknown cap accepted");
    if (efx_render_shape_polyline(line, 2, NULL, &bad_limit,
                                  EFX_BLEND_INHERIT) != EFX_RENDER_ERR_ARG)
        return fail("small miter limit accepted");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int stroke_overwide(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    efx_stroke_style s = {20.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                          EFX_STROKE_CAP_BUTT};
    int before = 0;
    shape_pool_at(&before);
    if (efx_render_shape_rect_stroke(10, 10, 20, 10, NULL, 0, 1, 0, 0, 0, &s,
                                     EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("overwide rect rc");
    int after_rect = 0;
    const efx_shape_vertex *v = shape_pool_at(&after_rect);
    float minx, miny, maxx, maxy;
    stroke_bounds(&v[before], after_rect - before, &minx, &miny, &maxx, &maxy);
    if (fabsf(minx - 0) > 0.001f || fabsf(miny - 0) > 0.001f ||
        fabsf(maxx - 40) > 0.001f || fabsf(maxy - 30) > 0.001f)
        return fail("overwide rect bounds");
    if (fabsf(tri_area_sum(&v[before], after_rect - before) - 1200.0f) > 0.01f)
        return fail("overwide rect area");
    int before_circle = after_rect;
    if (efx_render_shape_circle_stroke(100, 100, 10, 32, NULL, 0, 1, 0, 0, 0,
                                       &s,
                                       EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("overwide circle rc");
    int after_circle = 0;
    v = shape_pool_at(&after_circle);
    stroke_bounds(&v[before_circle], after_circle - before_circle, &minx,
                  &miny, &maxx, &maxy);
    if (fabsf(minx - 80) > 0.001f || fabsf(maxx - 120) > 0.001f ||
        fabsf(miny - 80) > 0.001f || fabsf(maxy - 120) > 0.001f)
        return fail("overwide circle bounds");
    float area = tri_area_sum(&v[before_circle], after_circle - before_circle);
    if (area < 1200.0f || area > 1300.0f) return fail("overwide circle area");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int stroke_transform(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_render_begin_frame();
    efx_stroke_style s = {4.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                          EFX_STROKE_CAP_BUTT};
    int before = 0;
    shape_pool_at(&before);
    int rc = efx_render_shape_rect_stroke(10, 20, 100, 40, NULL, 90, 2, 0, 0,
                                          0, &s, EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("transform rect rc");
    int after = 0;
    const efx_shape_vertex *v = shape_pool_at(&after);
    int n = after - before;
    if (fabsf(tri_area_sum(&v[before], n) - 4480.0f) > 0.2f)
        return fail("transform rect area");
    efx_affine m = efx_quad_matrix(10, 20, 50, 20, 90, 2);
    float corners[8] = {-2, -2, 102, -2, 102, 42, -2, 42};
    float exmin = 1e9f, eymin = 1e9f, exmax = -1e9f, eymax = -1e9f;
    for (int i = 0; i < 4; i++) {
        float x = m.a * corners[i * 2] + m.c * corners[i * 2 + 1] + m.tx;
        float y = m.b * corners[i * 2] + m.d * corners[i * 2 + 1] + m.ty;
        if (x < exmin) exmin = x;
        if (x > exmax) exmax = x;
        if (y < eymin) eymin = y;
        if (y > eymax) eymax = y;
    }
    float minx, miny, maxx, maxy;
    stroke_bounds(&v[before], n, &minx, &miny, &maxx, &maxy);
    if (fabsf(minx - exmin) > 0.002f || fabsf(miny - eymin) > 0.002f ||
        fabsf(maxx - exmax) > 0.002f || fabsf(maxy - eymax) > 0.002f)
        return fail("transform rect bounds");

    /* explicit origin pivots the whole stroke, including its width */
    int before2 = after;
    rc = efx_render_shape_rect_stroke(10, 20, 100, 40, NULL, 90, 2, 0, 0, 1,
                                      &s, EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("origin rect rc");
    int after2 = 0;
    v = shape_pool_at(&after2);
    m = efx_quad_matrix(10, 20, 0, 0, 90, 2);
    exmin = eymin = 1e9f;
    exmax = eymax = -1e9f;
    for (int i = 0; i < 4; i++) {
        float x = m.a * corners[i * 2] + m.c * corners[i * 2 + 1] + m.tx;
        float y = m.b * corners[i * 2] + m.d * corners[i * 2 + 1] + m.ty;
        if (x < exmin) exmin = x;
        if (x > exmax) exmax = x;
        if (y < eymin) eymin = y;
        if (y > eymax) eymax = y;
    }
    stroke_bounds(&v[before2], after2 - before2, &minx, &miny, &maxx, &maxy);
    if (fabsf(minx - exmin) > 0.002f || fabsf(miny - eymin) > 0.002f ||
        fabsf(maxx - exmax) > 0.002f || fabsf(maxy - eymax) > 0.002f)
        return fail("origin rect bounds");

    /* circle and polygon strokes use the same local-space transform */
    int before3 = after2;
    rc = efx_render_shape_circle_stroke(100, 100, 20, 32, NULL, 0, 2, 0, 0, 0,
                                        &s, EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("transform circle rc");
    int after3 = 0;
    v = shape_pool_at(&after3);
    stroke_bounds(&v[before3], after3 - before3, &minx, &miny, &maxx, &maxy);
    /* the 32-gon miter join pushes the outer radius to
     * (radius + halfWidth / cos(pi/32)) * scale */
    float outer = (20.0f + 2.0f / cosf((float)M_PI / 32.0f)) * 2.0f;
    if (fabsf(minx - (100 - outer)) > 0.03f ||
        fabsf(maxx - (100 + outer)) > 0.03f ||
        fabsf(miny - (100 - outer)) > 0.03f ||
        fabsf(maxy - (100 + outer)) > 0.03f)
        return fail("transform circle bounds");
    float carea = tri_area_sum(&v[before3], after3 - before3);
    if (carea < 1950.0f || carea > 2050.0f) return fail("transform circle area");

    int before4 = after3;
    float square[8] = {0, 0, 100, 0, 100, 100, 0, 100};
    rc = efx_render_shape_polygon_stroke(square, 4, NULL, 0, 2, 0, 0, 0, &s,
                                         EFX_BLEND_INHERIT);
    if (rc != EFX_RENDER_OK) return fail("transform polygon rc");
    int after4 = 0;
    v = shape_pool_at(&after4);
    float parea = tri_area_sum(&v[before4], after4 - before4);
    if (fabsf(parea - 6400.0f) > 0.2f)
        return fail("transform polygon area");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static int stroke_snapshot_order(void) {
    install_mock_sink();
    efx_render_set_viewport(640, 480);
    efx_camera2d cam1 = {640, 480, 320, 240, 2, 0};
    efx_render_set_camera(&cam1);
    efx_render_begin_frame();
    efx_stroke_style s = {4.0f, EFX_STROKE_JOIN_MITER, 4.0f,
                          EFX_STROKE_CAP_BUTT};
    if (efx_render_shape_rect_stroke(10, 20, 40, 20, NULL, 0, 1, 0, 0, 0, &s,
                                     EFX_BLEND_ADDITIVE) != EFX_RENDER_OK)
        return fail("snapshot stroke 1");
    efx_camera2d cam2 = {640, 480, 100, 100, 1, 0};
    efx_render_set_camera(&cam2);
    if (efx_render_shape_rect_stroke(10, 20, 40, 20, NULL, 0, 1, 0, 0, 0, &s,
                                     EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("snapshot stroke 2");
    int recs = 0;
    const efx_record *r = efx_render_records(&recs);
    if (recs != 2) return fail("snapshot records");
    if (r[0].u.triangles.blend != EFX_BLEND_ADDITIVE ||
        r[1].u.triangles.blend != EFX_BLEND_ALPHA)
        return fail("stroke blend snapshot");
    int vn = 0;
    const efx_shape_vertex *v = efx_render_shape_vertices(&vn);
    efx_affine view1 = efx_camera_matrix(&cam1, 640, 480);
    efx_affine model = efx_quad_matrix(10, 20, 20, 10, 0, 1);
    /* local (-2,-2) is the first strip vertex of the mitered rectangle */
    float wx = model.a * -2 + model.c * -2 + model.tx;
    float wy = model.b * -2 + model.d * -2 + model.ty;
    if (!feq(v[0].x, view1.a * wx + view1.c * wy + view1.tx) ||
        !feq(v[0].y, view1.b * wx + view1.d * wy + view1.ty))
        return fail("stroke camera snapshot 1");
    efx_affine view2 = efx_camera_matrix(&cam2, 640, 480);
    /* second record starts at the first record's vertex count */
    int off = r[0].u.triangles.vertex_count;
    if (!feq(v[off].x, view2.a * wx + view2.c * wy + view2.tx) ||
        !feq(v[off].y, view2.b * wx + view2.d * wy + view2.ty))
        return fail("stroke camera snapshot 2");

    /* painter's order: records keep their insertion order */
    efx_render_begin_frame();
    efx_render_quad(0, 0, 8, 8, 0, NULL, 0, 1, NULL, 0, 4, 4,
                    EFX_BLEND_INHERIT, 0);
    if (efx_render_shape_rect_stroke(20, 0, 8, 8, NULL, 0, 1, 0, 0, 0, &s,
                                     EFX_BLEND_INHERIT) != EFX_RENDER_OK)
        return fail("order stroke");
    efx_render_quad(40, 0, 8, 8, 0, NULL, 0, 1, NULL, 0, 4, 4,
                    EFX_BLEND_INHERIT, 0);
    r = efx_render_records(&recs);
    if (recs != 3) return fail("order record count");
    if (r[0].type != EFX_RECORD_QUAD || r[1].type != EFX_RECORD_TRIANGLES ||
        r[2].type != EFX_RECORD_QUAD)
        return fail("stroke painter order");
    if (!(r[0].sort_key < r[1].sort_key && r[1].sort_key < r[2].sort_key))
        return fail("stroke sort keys");
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* indexed textures: R8 format query, forced nearest sampling, no mipmaps,
 * dynamic updates carry the format through to the sink */
static int indexed_texture_format(void) {
    efx_render_shutdown();
    install_mock_sink();
    efx_render_reset_state();
    uint8_t idx[4] = {0, 1, 2, 3};
    uint8_t idx2[4] = {3, 2, 1, 0};
    g_tex_created = 0;
    g_tex_updated = 0;
    uint64_t t = efx_render_texture_create(2, 2, idx, EFX_TEX_WRAP_REPEAT,
                                           EFX_FILTER_LINEAR, 0, 1,
                                           EFX_TEX_FORMAT_INDEXED8);
    if (!t || !efx_render_texture_alive(t)) return fail("indexed create");
    if (efx_render_texture_format(t) != EFX_TEX_FORMAT_INDEXED8)
        return fail("indexed format query");
    int wrap = -1, filter = -1, mips = -1;
    efx_render_texture_sampler(t, &wrap, &filter, &mips);
    if (wrap != EFX_TEX_WRAP_REPEAT || filter != EFX_FILTER_NEAREST || mips != 0)
        return fail("indexed sampler normalization");
    if (g_last_tex_format != EFX_TEX_FORMAT_INDEXED8 ||
        g_last_tex_filter != EFX_FILTER_NEAREST)
        return fail("indexed sink create args");
    if (efx_render_texture_update(t, idx2) != EFX_RENDER_OK)
        return fail("indexed update");
    if (g_tex_updated != 1 || g_last_update_format != EFX_TEX_FORMAT_INDEXED8)
        return fail("indexed update sink args");
    if (efx_render_texture_create(2, 2, idx, EFX_TEX_WRAP_REPEAT,
                                  EFX_FILTER_NEAREST, 1, 0,
                                  EFX_TEX_FORMAT_INDEXED8) != 0)
        return fail("indexed mipmaps accepted");
    if (efx_render_texture_create(2, 2, idx, EFX_TEX_WRAP_REPEAT,
                                  EFX_FILTER_NEAREST, 1, 1,
                                  EFX_TEX_FORMAT_INDEXED8) != 0)
        return fail("indexed dynamic+mipmaps accepted");
    uint8_t rgba[4] = {255, 0, 0, 255};
    uint64_t tr = efx_render_texture_create(1, 1, rgba, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_LINEAR, 0, 0,
                                            EFX_TEX_FORMAT_RGBA8);
    if (!tr || efx_render_texture_format(tr) != EFX_TEX_FORMAT_RGBA8 ||
        g_last_tex_format != EFX_TEX_FORMAT_RGBA8 ||
        g_last_tex_filter != EFX_FILTER_LINEAR)
        return fail("rgba format unchanged");
    if (efx_render_texture_format(0) != -1)
        return fail("bad handle format");
    efx_render_texture_destroy(t);
    efx_render_texture_destroy(tr);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

/* fixed 256x256 palette table: grayscale default, row writes, dirty-frame
 * coalescing, hidden atlas creation/update, reset on game swap */
static int palette_table(void) {
    efx_render_shutdown();
    install_mock_sink();
    efx_render_reset_state();
    const uint8_t *p = efx_render_palette_data();
    if (!p) return fail("palette data");
    for (int i = 0; i < 256; i++) {
        const uint8_t *e = p + (size_t)i * 4;
        if (e[0] != i || e[1] != i || e[2] != i || e[3] != 255)
            return fail("default palette ramp");
    }
    const uint8_t *row5 = p + (size_t)5 * 256 * 4;
    if (row5[200 * 4] != 200 || row5[200 * 4 + 3] != 255)
        return fail("default all rows ramp");
    uint8_t row[256 * 4];
    for (int i = 0; i < 256 * 4; i++) row[i] = (uint8_t)(i * 7 + 3);
    if (efx_render_palette_set(3, row) != EFX_RENDER_OK)
        return fail("set row");
    p = efx_render_palette_data();
    if (memcmp(p + (size_t)3 * 256 * 4, row, sizeof(row)) != 0)
        return fail("set row bytes");
    if (efx_render_palette_set(-1, row) != EFX_RENDER_ERR_ARG ||
        efx_render_palette_set(256, row) != EFX_RENDER_ERR_ARG ||
        efx_render_palette_set(0, NULL) != EFX_RENDER_ERR_ARG)
        return fail("palette invalid index accepted");
    if (memcmp(p + (size_t)3 * 256 * 4, row, sizeof(row)) != 0)
        return fail("invalid set mutated row");
    int created = g_tex_created, updated = g_tex_updated;
    efx_render_palette_sync();
    if (g_tex_created != created + 1 ||
        g_last_tex_format != EFX_TEX_FORMAT_RGBA8)
        return fail("palette atlas lazy create");
    if (!efx_render_palette_texture()) return fail("palette handle missing");
    int updated_after = g_tex_updated;
    efx_render_palette_sync();
    if (g_tex_updated != updated_after)
        return fail("clean palette uploaded twice");
    uint8_t row2[256 * 4];
    memset(row2, 9, sizeof(row2));
    efx_render_palette_set(4, row2);
    efx_render_palette_set(5, row2);
    efx_render_palette_sync();
    if (g_tex_updated != updated_after + 1)
        return fail("multiple setPalette not coalesced");
    efx_render_palette_sync();
    if (g_tex_updated != updated_after + 1)
        return fail("clean palette update repeated");
    /* game swap/reset restores the default ramp */
    efx_render_reset();
    p = efx_render_palette_data();
    if (p[0] != 0 || p[3] != 255 || p[200 * 4] != 200 ||
        p[(size_t)3 * 256 * 4] != 0)
        return fail("palette not reset on game swap");
    created = g_tex_created;
    efx_render_palette_sync();
    if (g_tex_created != created + 1)
        return fail("palette atlas not recreated after reset");
    (void)updated;
    efx_render_shutdown();
    return 0;
}

/* indexed draws: record palette fields, palette-aware quad/billboard runs,
 * RGBA8 runs ignore palette, particle record snapshots config palette */
static int palette_batching(void) {
    efx_render_shutdown();
    install_mock_sink();
    efx_render_reset_state();
    uint8_t idx[4] = {0, 1, 2, 3};
    uint8_t rgba[4] = {255, 0, 0, 255};
    uint64_t ti = efx_render_texture_create(2, 2, idx, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_NEAREST, 0, 0,
                                            EFX_TEX_FORMAT_INDEXED8);
    uint64_t tr = efx_render_texture_create(2, 2, rgba, EFX_TEX_WRAP_REPEAT,
                                            EFX_FILTER_LINEAR, 0, 0,
                                            EFX_TEX_FORMAT_RGBA8);
    if (!ti || !tr) return fail("fixtures");
    efx_render_begin_frame();
    efx_render_quad(0, 0, 2, 2, ti, NULL, 0, 1, NULL, 0, 1, 1,
                    EFX_BLEND_INHERIT, 1);
    efx_render_quad(3, 0, 2, 2, ti, NULL, 0, 1, NULL, 0, 1, 1,
                    EFX_BLEND_INHERIT, 1);
    efx_render_quad(6, 0, 2, 2, ti, NULL, 0, 1, NULL, 0, 1, 1,
                    EFX_BLEND_INHERIT, 2);
    efx_render_quad(9, 0, 2, 2, tr, NULL, 0, 1, NULL, 0, 1, 1,
                    EFX_BLEND_INHERIT, 1);
    efx_render_quad(12, 0, 2, 2, tr, NULL, 0, 1, NULL, 0, 1, 1,
                    EFX_BLEND_INHERIT, 2);
    int n = 0;
    const efx_draw_run *runs = efx_render_runs(&n);
    if (n != 3) return fail("indexed quad run count");
    if (runs[0].texture != ti || runs[0].count != 2 ||
        runs[0].palette != 1 || runs[1].count != 1 ||
        runs[1].palette != 2 || runs[2].texture != tr ||
        runs[2].count != 2 || runs[2].palette != 0)
        return fail("indexed/rgba quad run keys");
    const efx_record *recs = efx_render_records(NULL);
    if (recs[0].u.quad.palette != 1 || recs[1].u.quad.palette != 1 ||
        recs[2].u.quad.palette != 2 || recs[3].u.quad.palette != 1)
        return fail("quad palette record fields");

    efx_render_begin_frame();
    efx_camera3d cam = {{0, 2, 5}, {0, 0, 0}, 60, 0.1f, 100};
    efx_render_set_camera3d(&cam);
    float pos[3] = {0, 0, 0};
    efx_render_billboard(ti, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 1);
    efx_render_billboard(ti, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 1);
    efx_render_billboard(ti, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 2);
    efx_render_billboard(tr, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 1);
    efx_render_billboard(tr, pos, 1, 1, NULL, 0, EFX_FACING_VIEW, NULL, 1,
                         NULL, 0, EFX_BLEND_INHERIT, 2);
    const efx_billboard_run *bruns = efx_render_billboard_runs(&n);
    if (n != 3) return fail("palette billboard run count");
    if (bruns[0].texture != ti || bruns[0].count != 2 ||
        bruns[0].palette != 1 || bruns[1].count != 1 ||
        bruns[1].palette != 2 || bruns[2].texture != tr ||
        bruns[2].count != 2 || bruns[2].palette != 0)
        return fail("palette billboard run keys");
    recs = efx_render_records(NULL);
    if (recs[0].u.billboard.palette != 1 ||
        recs[2].u.billboard.palette != 2)
        return fail("billboard palette record fields");

    efx_render_begin_frame();
    efx_particle_config pc;
    memset(&pc, 0, sizeof(pc));
    pc.texture = ti;
    pc.max = 4;
    pc.space = EFX_SPACE_WORLD;
    pc.facing = EFX_FACING_VIEW;
    pc.blend = EFX_BLEND_INHERIT;
    pc.palette = 4;
    pc.life_min = 1;
    pc.life_max = 1;
    pc.emitter_lifetime = -1;
    pc.speed_scale = 1;
    pc.size_count = 1;
    pc.sizes[0] = 1;
    pc.color_count = 1;
    pc.colors[0][0] = pc.colors[0][1] = 1;
    pc.colors[0][2] = pc.colors[0][3] = 1;
    int err = 0;
    uint64_t ps = efx_render_particles_create(&pc, &err);
    if (!ps) return fail("particle create");
    efx_render_particles_draw(ps);
    recs = efx_render_records(NULL);
    if (recs[0].u.particles.palette != 4)
        return fail("particle palette snapshot");
    pc.palette = 5;
    if (efx_render_particles_set(ps, &pc) != EFX_RENDER_OK)
        return fail("particle palette set");
    efx_render_particles_draw(ps);
    recs = efx_render_records(NULL);
    if (recs[0].u.particles.palette != 4 || recs[1].u.particles.palette != 5)
        return fail("particle palette per-record snapshot");
    pc.palette = 300;
    if (efx_render_particles_set(ps, &pc) == EFX_RENDER_OK)
        return fail("particle palette out of range accepted");
    efx_render_particles_destroy(ps);
    efx_render_texture_destroy(ti);
    efx_render_texture_destroy(tr);
    efx_render_end_frame();
    efx_render_shutdown();
    return 0;
}

static const efx_test_case cases[] = {
    EFX_CASE(compose_camera),
    EFX_CASE(compose_quad),
    EFX_CASE(value_snapshot),
    EFX_CASE(default_camera_viewport),
    EFX_CASE(blend_snapshot),
    EFX_CASE(record_budget),
    EFX_CASE(texture_lifecycle),
    EFX_CASE(render_reset),
    EFX_CASE(texture_sinkless),
    EFX_CASE(texture_mipmaps),
    EFX_CASE(texture_dynamic_update),
    EFX_CASE(texture_dynamic_sinkless),
    EFX_CASE(texture_region_update),
    EFX_CASE(texture_dynamic_retained),
    EFX_CASE(indexed_texture_format),
    EFX_CASE(palette_table),
    EFX_CASE(palette_batching),
    EFX_CASE(record_fields),
    EFX_CASE(batching),
    EFX_CASE(shape_rect_circle),
    EFX_CASE(shape_polygon),
    EFX_CASE(shape_transform_snapshot),
    EFX_CASE(shape_target_sinkless),
    EFX_CASE(shape_batching),
    EFX_CASE(shape_budget),
    EFX_CASE(stroke_path_normalization),
    EFX_CASE(stroke_rect_area),
    EFX_CASE(stroke_miter_limits),
    EFX_CASE(stroke_caps),
    EFX_CASE(stroke_overwide),
    EFX_CASE(stroke_transform),
    EFX_CASE(stroke_snapshot_order),
    EFX_CASE(meshdata_validation),
    EFX_CASE(meshdata_skinning),
    EFX_CASE(mesh_lifecycle),
    EFX_CASE(mesh_sinkless),
    EFX_CASE(mesh_record_fields),
    EFX_CASE(blend_overrides),
    EFX_CASE(mesh_record_order),
    EFX_CASE(mesh_record_texture_identity),
    EFX_CASE(mesh_record_budget),
    EFX_CASE(mesh_runs),
    EFX_CASE(meshdata_bounds),
    EFX_CASE(mesh_frustum_cull),
    EFX_CASE(mesh_cull_budget),
    EFX_CASE(mesh_cull_skinned),
    EFX_CASE(lights_state),
    EFX_CASE(light_snapshot),
    EFX_CASE(shadow_fit),
    EFX_CASE(shadows_state),
    EFX_CASE(fog_state),
    EFX_CASE(fog_reference),
    EFX_CASE(material_binding),
    EFX_CASE(lighting_reference),
    EFX_CASE(lighting_toon),
    EFX_CASE(alpha_route_snapshot),
    EFX_CASE(material_maps),
    EFX_CASE(map_retention),
    EFX_CASE(lighting_maps),
    EFX_CASE(render_target_lifecycle),
    EFX_CASE(target_deferred_release),
    EFX_CASE(segmentation),
    EFX_CASE(viewport3d),
    EFX_CASE(clip_rect),
    EFX_CASE(target_redirection),
    EFX_CASE(feedback_guard),
    EFX_CASE(post_registry),
    EFX_CASE(post_fast_path),
    EFX_CASE(post_render_scale),
    EFX_CASE(post_surface_size),
    EFX_CASE(post_user_target_raw),
    EFX_CASE(skin_bind_local),
    EFX_CASE(skin_invalid_target),
    EFX_CASE(skin_sampling),
    EFX_CASE(skin_lbs),
    EFX_CASE(skin_pose_blend),
    EFX_CASE(mesh_skin_buffers),
    EFX_CASE(mesh_pose_repose),
    EFX_CASE(mesh_skinned_flag),
    EFX_CASE(mesh_rig_queries),
    EFX_CASE(mesh_library_slots),
    EFX_CASE(mesh_skin_lifecycle),
    EFX_CASE(billboard_basis),
    EFX_CASE(particle_config_validation),
    EFX_CASE(particle_emit_step),
    EFX_CASE(particle_interpolation),
    EFX_CASE(billboard_record_fields),
    EFX_CASE(billboard_batching),
};

int main(int argc, char **argv) {
    return efx_test_main(cases, sizeof(cases) / sizeof(cases[0]), argc, argv);
}
