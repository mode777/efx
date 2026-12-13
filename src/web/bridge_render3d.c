#include "bridge_internal.h"
#include "render/render_heightfield.h"

/* ------------------------------------------------- F3 (3D core) */

EMSCRIPTEN_KEEPALIVE const char *efx_bridge_js_prelude(void) {
    return EFX_JS_PRELUDE; /* NUL-terminated; EFX_JS_PRELUDE_LEN bytes */
}

/* F18: normalized values arrive from the shared prelude; returns an
 * EFX_RENDER_* code the JS wrapper maps to an exception. */
EMSCRIPTEN_KEEPALIVE int efx_bridge_set_viewport_3d(int active, float x,
                                                    float y, float w,
                                                    float h) {
    return efx_render_set_viewport3d(active, x, y, w, h);
}

/* Headless/Node harness: the explicit 2D frame is engine state even before
 * the input module publishes a frame extent. */
EMSCRIPTEN_KEEPALIVE float efx_bridge_render_frame_w(void) {
    float w = 0.0f, h = 0.0f;
    efx_render_frame_extent(&w, &h);
    return w;
}

EMSCRIPTEN_KEEPALIVE float efx_bridge_render_frame_h(void) {
    float w = 0.0f, h = 0.0f;
    efx_render_frame_extent(&w, &h);
    return h;
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_set_camera3d(float px, float py, float pz,
                                                  float tx, float ty, float tz,
                                                  float fov, float near_z,
                                                  float far_z) {
    efx_camera3d cam;
    memset(&cam, 0, sizeof(cam));
    cam.pos[0] = px;
    cam.pos[1] = py;
    cam.pos[2] = pz;
    cam.target[0] = tx;
    cam.target[1] = ty;
    cam.target[2] = tz;
    cam.fov = fov;
    cam.near_z = near_z;
    cam.far_z = far_z;
    efx_render_set_camera3d(&cam);
}

/* screenRay wire: origin (3), direction (3), rc — 0 ok, -1 no 3D camera,
 * -2 degenerate camera or extent (same messages as the desktop binding) */
EMSCRIPTEN_KEEPALIVE int efx_bridge_screen_ray(double sx, double sy,
                                               double extent_w,
                                               double extent_h, double *out) {
    float origin[3], dir[3];
    int rc = efx_render_screen_ray(sx, sy, extent_w, extent_h, origin, dir);
    if (rc == 0) {
        for (int i = 0; i < 3; i++) {
            out[i] = origin[i];
            out[3 + i] = dir[i];
        }
    }
    return rc;
}

/* MeshData slot table (mirrors the desktop api.c wrapper ownership).
   Surfaces arrive one at a time from JS: they are validated as a probe
   MeshData, then their storage moves into the staging array; commit
   assembles the final efx_meshdata. */
typedef struct {
    efx_surface *staged; /* surface_count entries; storage NULL until filled */
    int filled;
    efx_meshdata *md;    /* set by commit */
    int alive;
    int surface_count;
} wmd_slot;

static struct {
    wmd_slot *slots;
    int count, cap;
} WMD;

static wmd_slot *wmd_get(int id) {
    if (id <= 0 || id > WMD.count) {
        return NULL;
    }
    return &WMD.slots[id - 1];
}

static void wmd_release(wmd_slot *s) {
    if (s->staged) {
        for (int i = 0; i < s->surface_count; i++) {
            efx_surface *sf = &s->staged[i];
            free(sf->positions);
            free(sf->normals);
            free(sf->uvs);
            free(sf->colors);
            free(sf->joints);
            free(sf->weights);
            free(sf->indices);
        }
        free(s->staged);
        s->staged = NULL;
    }
    efx_meshdata_destroy(s->md);
    s->md = NULL;
}

/* append a committed MeshData to the web slot table (1-based id) */
static int wmd_add_md(efx_meshdata *md) {
    if (WMD.count >= WMD.cap) {
        int cap = WMD.cap ? WMD.cap * 2 : 16;
        wmd_slot *grown = realloc(WMD.slots, (size_t)cap * sizeof(wmd_slot));
        if (!grown) {
            return 0;
        }
        WMD.slots = grown;
        WMD.cap = cap;
    }
    wmd_slot *s = &WMD.slots[WMD.count];
    memset(s, 0, sizeof(*s));
    s->md = md;
    s->alive = 1;
    s->surface_count = md->surface_count;
    WMD.count++;
    return WMD.count;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_meshdata_create(int surface_count) {
    if (surface_count < 1 || surface_count > EFX_MESH_MAX_SURFACES) {
        return 0;
    }
    if (WMD.count >= WMD.cap) {
        int cap = WMD.cap ? WMD.cap * 2 : 16;
        wmd_slot *grown = realloc(WMD.slots, (size_t)cap * sizeof(wmd_slot));
        if (!grown) {
            return 0;
        }
        WMD.slots = grown;
        WMD.cap = cap;
    }
    wmd_slot *s = &WMD.slots[WMD.count];
    memset(s, 0, sizeof(*s));
    s->staged = calloc((size_t)surface_count, sizeof(efx_surface));
    if (!s->staged) {
        return 0;
    }
    s->surface_count = surface_count;
    s->alive = 1;
    WMD.count++;
    return WMD.count;
}

/* fill one staged surface; returns 0 ok, EFX_MESHERR_* on validation
   failure (the staged MeshData is released; the JS layer throws) */
EMSCRIPTEN_KEEPALIVE int efx_bridge_meshdata_surface(int id, int index,
                                                     const float *positions,
                                                     int positions_len,
                                                     const float *normals,
                                                     int normals_len,
                                                     const float *uvs,
                                                     int uvs_len,
                                                     const float *colors,
                                                     int colors_len,
                                                     const uint32_t *joints,
                                                     int joints_len,
                                                     const float *weights,
                                                     int weights_len,
                                                     const uint32_t *indices,
                                                     int indices_len,
                                                     const float *uvs1,
                                                     int uvs1_len) {
    wmd_slot *s = wmd_get(id);
    if (!s || !s->alive || index < 0 || index >= s->surface_count) {
        return EFX_MESHERR_COUNT;
    }
    efx_surface_src src;
    memset(&src, 0, sizeof(src));
    src.positions = positions;
    src.positions_len = positions_len;
    src.normals = normals;
    src.normals_len = normals_len;
    src.uvs = uvs;
    src.uvs_len = uvs_len;
    src.uvs1 = uvs1;
    src.uvs1_len = uvs1_len;
    src.colors = colors;
    src.colors_len = colors_len;
    src.joints = joints;
    src.joints_len = joints_len;
    src.weights = weights;
    src.weights_len = weights_len;
    src.indices = indices;
    src.indices_len = indices_len;
    int err = 0;
    efx_meshdata *probe = efx_meshdata_create(&src, 1, &err);
    if (!probe) {
        wmd_release(s);
        s->alive = 0;
        return err;
    }
    /* transfer the validated surface storage into the staging slot */
    s->staged[index] = probe->surfaces[0];
    free(probe->surfaces);
    free(probe);
    s->filled++;
    return EFX_MESHERR_OK;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_meshdata_surface_count(int id) {
    wmd_slot *s = wmd_get(id);
    if (!s || !s->alive || !s->md) {
        return -1;
    }
    return s->md->surface_count;
}

/* assemble the final MeshData; returns 0 ok, EFX_MESHERR_* on failure */
EMSCRIPTEN_KEEPALIVE int efx_bridge_meshdata_commit(int id) {
    wmd_slot *s = wmd_get(id);
    if (!s || !s->alive || !s->staged) {
        return EFX_MESHERR_COUNT;
    }
    if (s->filled != s->surface_count) {
        wmd_release(s);
        s->alive = 0;
        return EFX_MESHERR_LEN;
    }
    s->md = malloc(sizeof(efx_meshdata));
    if (!s->md) {
        wmd_release(s);
        s->alive = 0;
        return EFX_MESHERR_NOMEM;
    }
    s->md->surface_count = s->surface_count;
    s->md->surfaces = s->staged;
    s->md->rig = NULL; /* script-built meshes carry no rig payload */
    s->staged = NULL; /* ownership moved into the meshdata */
    /* the bridge assembles the MeshData by hand (no efx_meshdata_create),
     * so the bounds scan happens here — keep paired with the override
     * export below and src/web/js/audio.js */
    efx_meshdata_compute_bounds(s->md);
    return EFX_MESHERR_OK;
}

/* createMeshData { bounds } override (mesh frustum culling): six floats
 * min.xyz, max.xyz stored verbatim. Paired with the commit-path scan above. */
EMSCRIPTEN_KEEPALIVE int efx_bridge_meshdata_set_bounds(int id,
                                                        const float *v,
                                                        int has) {
    wmd_slot *s = wmd_get(id);
    if (!s || !s->alive || !s->md || !v) {
        return -1;
    }
    if (has) {
        efx_meshdata_set_bounds(s->md, v, v + 3);
    }
    return 0;
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_meshdata_destroy(int id) {
    wmd_slot *s = wmd_get(id);
    if (!s || !s->alive) {
        return;
    }
    s->alive = 0;
    wmd_release(s);
}

/* image-heightfield: build a MeshData slot from an image's luminance (same
 * slot table as createMeshData, so createMesh/surfaceCount/destroy are
 * unchanged). Returns the 1-based slot id, or -EFX_HF_ERR_* (the JS layer
 * maps the codes to the canonical messages, matching the desktop wire). */
EMSCRIPTEN_KEEPALIVE int efx_bridge_make_heightfield(int img_id, int rx, int ry,
                                                     int rw, int rh, int step,
                                                     double height,
                                                     double size) {
    int w, h;
    const uint8_t *pixels = NULL;
    if (!web_image_view(img_id, &w, &h, &pixels)) {
        return -EFX_HF_ERR_RANGE;
    }
    efx_image img;
    img.width = w;
    img.height = h;
    img.pixels = (uint8_t *)pixels;
    efx_heightfield_opts opts;
    memset(&opts, 0, sizeof(opts));
    opts.region_x = rx;
    opts.region_y = ry;
    opts.region_w = rw;
    opts.region_h = rh;
    opts.step = step;
    opts.height = (float)height;
    opts.size = (float)size;
    int err = 0;
    efx_meshdata *md = efx_heightfield_build(&img, &opts, &err);
    if (!md) {
        return -err;
    }
    if (WMD.count >= WMD.cap) {
        int cap = WMD.cap ? WMD.cap * 2 : 16;
        wmd_slot *grown = realloc(WMD.slots, (size_t)cap * sizeof(wmd_slot));
        if (!grown) {
            efx_meshdata_destroy(md);
            return -EFX_HF_ERR_NOMEM;
        }
        WMD.slots = grown;
        WMD.cap = cap;
    }
    wmd_slot *s = &WMD.slots[WMD.count];
    memset(s, 0, sizeof(*s));
    s->md = md;
    s->alive = 1;
    s->surface_count = md->surface_count;
    WMD.count++;
    return WMD.count;
}

/* F6b: import a glTF mesh straight into a MeshData slot (same slot table as
 * createMeshData, so createMesh/surfaceCount/destroy are unchanged). Returns
 * the 1-based slot id, or 0 on failure. */
EMSCRIPTEN_KEEPALIVE int efx_bridge_load_meshdata(const char *path, int has_mesh,
                                                  int is_name, int index,
                                                  const char *name) {
    if (!W.resource || !path) {
        return 0;
    }
    efx_gltf_mesh_opts opts;
    memset(&opts, 0, sizeof(opts));
    opts.has_mesh = has_mesh;
    opts.is_name = is_name;
    opts.mesh_index = index;
    opts.mesh_name = name;
    int e = EFX_GLTF_OK;
    efx_meshdata *md = efx_gltf_load_meshdata(W.resource, path, &opts, &e);
    /* negative codes are loader failures the prelude maps to messages
     * (ADR 0049 D4): -err for glTF errors */
    if (!md) {
        return -e;
    }
    if (WMD.count >= WMD.cap) {
        int cap = WMD.cap ? WMD.cap * 2 : 16;
        wmd_slot *grown = realloc(WMD.slots, (size_t)cap * sizeof(wmd_slot));
        if (!grown) {
            efx_meshdata_destroy(md);
            return -6;
        }
        WMD.slots = grown;
        WMD.cap = cap;
    }
    wmd_slot *s = &WMD.slots[WMD.count];
    memset(s, 0, sizeof(*s));
    s->md = md;
    s->alive = 1;
    s->surface_count = md->surface_count;
    WMD.count++;
    return WMD.count;
}

/* F15 glTF documents and external animation libraries (same slot-table
   discipline as MeshData; ids are 1-based and never reused concurrently). */
typedef struct {
    efx_gltf_document *doc;
    int alive;
} wdoc_slot;

typedef struct {
    efx_animation_library *lib;
    int alive;
} wlib_slot;

static struct {
    wdoc_slot *slots;
    int count, cap;
} WDOC;

static struct {
    wlib_slot *slots;
    int count, cap;
} WLIB;

static wdoc_slot *wdoc_get(int id) {
    if (id <= 0 || id > WDOC.count) {
        return NULL;
    }
    return &WDOC.slots[id - 1];
}

static wlib_slot *wlib_get(int id) {
    if (id <= 0 || id > WLIB.count) {
        return NULL;
    }
    return &WLIB.slots[id - 1];
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_gltf_open(const char *path) {
    if (!W.resource || !path) {
        return -EFX_GLTF_ERR_IO;
    }
    int err = EFX_GLTF_OK;
    efx_gltf_document *doc =
        efx_gltf_document_open(W.resource, path, &err);
    if (!doc) {
        return -err;
    }
    if (WDOC.count >= WDOC.cap) {
        int cap = WDOC.cap ? WDOC.cap * 2 : 8;
        wdoc_slot *grown = realloc(WDOC.slots, (size_t)cap * sizeof(*grown));
        if (!grown) {
            efx_gltf_document_destroy(doc);
            return -EFX_GLTF_ERR_NOMEM;
        }
        WDOC.slots = grown;
        WDOC.cap = cap;
    }
    wdoc_slot *s = &WDOC.slots[WDOC.count];
    memset(s, 0, sizeof(*s));
    s->doc = doc;
    s->alive = 1;
    WDOC.count++;
    return WDOC.count;
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_gltf_destroy(int id) {
    wdoc_slot *s = wdoc_get(id);
    if (!s || !s->alive) {
        return;
    }
    s->alive = 0;
    efx_gltf_document_destroy(s->doc);
    s->doc = NULL;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_gltf_mesh_count(int id) {
    wdoc_slot *s = wdoc_get(id);
    return (s && s->alive) ? efx_gltf_document_mesh_count(s->doc) : -1;
}

EMSCRIPTEN_KEEPALIVE const char *efx_bridge_gltf_mesh_name(int id, int i) {
    wdoc_slot *s = wdoc_get(id);
    return (s && s->alive) ? efx_gltf_document_mesh_name(s->doc, i) : NULL;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_gltf_animation_count(int id) {
    wdoc_slot *s = wdoc_get(id);
    return (s && s->alive) ? efx_gltf_document_animation_count(s->doc) : -1;
}

EMSCRIPTEN_KEEPALIVE const char *efx_bridge_gltf_animation_name(int id,
                                                                int i) {
    wdoc_slot *s = wdoc_get(id);
    return (s && s->alive) ? efx_gltf_document_animation_name(s->doc, i)
                           : NULL;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_gltf_create_meshdata(
    int id, int has_mesh, int is_name, int index, const char *name) {
    wdoc_slot *s = wdoc_get(id);
    if (!s || !s->alive) {
        return -EFX_GLTF_ERR_IO;
    }
    efx_gltf_mesh_opts opts;
    memset(&opts, 0, sizeof(opts));
    opts.has_mesh = has_mesh;
    opts.is_name = is_name;
    opts.mesh_index = index;
    opts.mesh_name = name;
    int err = EFX_GLTF_OK;
    efx_meshdata *md = efx_gltf_document_meshdata(s->doc, &opts, &err);
    if (!md) {
        return -err;
    }
    int wid = wmd_add_md(md);
    if (!wid) {
        efx_meshdata_destroy(md);
        return -EFX_GLTF_ERR_NOMEM;
    }
    return wid;
}

static int wlib_add(efx_animation_library *lib) {
    if (WLIB.count >= WLIB.cap) {
        int cap = WLIB.cap ? WLIB.cap * 2 : 8;
        wlib_slot *grown = realloc(WLIB.slots, (size_t)cap * sizeof(*grown));
        if (!grown) {
            return 0;
        }
        WLIB.slots = grown;
        WLIB.cap = cap;
    }
    wlib_slot *s = &WLIB.slots[WLIB.count];
    memset(s, 0, sizeof(*s));
    s->lib = lib;
    s->alive = 1;
    WLIB.count++;
    return WLIB.count;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_gltf_create_library(int id) {
    wdoc_slot *s = wdoc_get(id);
    if (!s || !s->alive) {
        return -EFX_GLTF_ERR_IO;
    }
    int err = EFX_GLTF_OK;
    efx_animation_library *lib =
        efx_gltf_document_animation_library(s->doc, &err);
    if (!lib) {
        return -err;
    }
    int wid = wlib_add(lib);
    if (!wid) {
        efx_animation_library_free(lib);
        return -EFX_GLTF_ERR_NOMEM;
    }
    return wid;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_load_animation_library(const char *path) {
    if (!W.resource || !path) {
        return -EFX_GLTF_ERR_IO;
    }
    int err = EFX_GLTF_OK;
    efx_animation_library *lib =
        efx_gltf_load_animation_library(W.resource, path, &err);
    if (!lib) {
        return -err;
    }
    int wid = wlib_add(lib);
    if (!wid) {
        efx_animation_library_free(lib);
        return -EFX_GLTF_ERR_NOMEM;
    }
    return wid;
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_library_destroy(int id) {
    wlib_slot *s = wlib_get(id);
    if (!s || !s->alive) {
        return;
    }
    s->alive = 0;
    efx_animation_library_free(s->lib);
    s->lib = NULL;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_library_clip_count(int id) {
    wlib_slot *s = wlib_get(id);
    return (s && s->alive) ? s->lib->clip_count : -1;
}

EMSCRIPTEN_KEEPALIVE const char *efx_bridge_library_clip_name(int id, int i) {
    wlib_slot *s = wlib_get(id);
    if (!s || !s->alive || i < 0 || i >= s->lib->clip_count) {
        return NULL;
    }
    return s->lib->clips[i].name;
}

EMSCRIPTEN_KEEPALIVE double efx_bridge_library_clip_duration(int id, int i) {
    wlib_slot *s = wlib_get(id);
    if (!s || !s->alive || i < 0 || i >= s->lib->clip_count) {
        return -1.0;
    }
    return (double)efx_animation_library_clip_duration(s->lib, i);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_library_clip_track_count(int id, int i) {
    wlib_slot *s = wlib_get(id);
    if (!s || !s->alive || i < 0 || i >= s->lib->clip_count) {
        return -1;
    }
    return s->lib->clips[i].channel_count;
}

EMSCRIPTEN_KEEPALIVE double efx_bridge_mesh_create(int id) {


    wmd_slot *s = wmd_get(id);
    if (!s || !s->alive || !s->md) {
        return 0;
    }
    return (double)efx_render_mesh_create(s->md);
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_mesh_destroy(double handle) {
    efx_render_mesh_destroy((uint64_t)handle);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_surface_count(double handle) {
    return efx_render_mesh_surface_count((uint64_t)handle);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_skinned(double handle) {
    return efx_render_mesh_skinned((uint64_t)handle);
}

/* Mesh.bounds: writes min.xyz, max.xyz (6 floats) into `out`; 1 ok */
EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_bounds(double handle, float *out) {
    float bmin[3], bmax[3];
    if (!out || !efx_render_mesh_bounds((uint64_t)handle, bmin, bmax)) {
        return 0;
    }
    memcpy(out, bmin, 3 * sizeof(float));
    memcpy(out + 3, bmax, 3 * sizeof(float));
    return 1;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_draw_mesh(double handle,
                                              const float *transform,
                                              const float *color,
                                              int skinned,
                                              int depth_write,
                                              int cull) {
    return efx_render_mesh((uint64_t)handle, transform, color, skinned,
                           depth_write, cull);
}

/* F7: one wire pose sample: [clip_index, time, weight] per entry */
EMSCRIPTEN_KEEPALIVE int efx_bridge_pose_mesh(double handle,
                                              const float *wire, int count) {
    if (count < 0) {
        return EFX_RENDER_ERR_INDEX;
    }
    efx_pose_sample *samples = NULL;
    if (count > 0) {
        samples = malloc((size_t)count * sizeof(*samples));
        if (!samples) {
            return EFX_RENDER_ERR_NOMEM;
        }
        for (int i = 0; i < count; i++) {
            samples[i].clip = (int)wire[i * 3];
            samples[i].time = wire[i * 3 + 1];
            samples[i].weight = wire[i * 3 + 2];
        }
    }
    int rc = efx_render_mesh_pose((uint64_t)handle, samples, count);
    free(samples);
    return rc;
}

/* resolve a clip name to its index for the web binding's name lookup */
EMSCRIPTEN_KEEPALIVE int efx_bridge_find_clip(double handle, const char *name) {
    return efx_render_mesh_find_clip((uint64_t)handle, name);
}

/* F15: default/named addressing, library slots, and rig queries. */
EMSCRIPTEN_KEEPALIVE int efx_bridge_resolve_clip(double handle,
                                                 const char *identifier) {
    return efx_render_mesh_resolve_clip((uint64_t)handle, identifier);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_default_clip_count(double handle) {
    return efx_render_mesh_default_clip_count((uint64_t)handle);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_default_clip_at(double handle, int index) {
    return efx_render_mesh_default_clip_at((uint64_t)handle, index);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_library_count(double handle) {
    return efx_render_mesh_library_count((uint64_t)handle);
}

EMSCRIPTEN_KEEPALIVE const char *efx_bridge_mesh_library_name(double handle,
                                                              int index) {
    return efx_render_mesh_library_name((uint64_t)handle, index);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_set_library(double handle, int lib_id,
                                                     const char *name) {
    wlib_slot *l = wlib_get(lib_id);
    if (!l || !l->alive) {
        return EFX_RENDER_ERR_HANDLE;
    }
    return efx_render_mesh_set_animation_library((uint64_t)handle, l->lib,
                                                 name ? name : "");
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_remove_library(double handle,
                                                        const char *name) {
    return efx_render_mesh_remove_animation_library((uint64_t)handle,
                                                    name ? name : "");
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_joint_count(double handle) {
    return efx_render_mesh_joint_count((uint64_t)handle);
}

EMSCRIPTEN_KEEPALIVE const char *efx_bridge_mesh_joint_name(double handle,
                                                            int joint) {
    return efx_render_mesh_joint_name((uint64_t)handle, joint);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_find_joint(double handle,
                                                    const char *name) {
    return efx_render_mesh_find_joint((uint64_t)handle, name);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_joint_matrix(double handle,
                                                      int joint, float *out) {
    return efx_render_mesh_joint_matrix((uint64_t)handle, joint, out) ==
           EFX_RENDER_OK;
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_skin_matrix(double handle,
                                                     int joint, float *out) {
    return efx_render_mesh_skin_matrix((uint64_t)handle, joint, out) ==
           EFX_RENDER_OK;
}

/* ------------------------------------------------- F4a (lighting) */

/* mat layout: ambient[4], diffuse[4], specular[4], emissive[4], shininess,
 * blend, unlit, alphaMode, hasAmbientColor, ambientMapChannel,
 * ambientMapStrength, ambientMapUV, toonThreshold, toonSoftness, toonEnabled;
 * maps (F4b): [ambient, diffuse, specular, emissive, alphaMask] as doubles
 * (a float would truncate a 64-bit texture handle) */
static void bridge_mat_from_wire(efx_material *m, const float *f,
                                 const double *maps) {
    if (!f) {
        efx_material_default(m);
        return;
    }
    for (int i = 0; i < 4; i++) {
        m->ambient[i] = f[i];
        m->diffuse[i] = f[4 + i];
        m->specular[i] = f[8 + i];
        m->emissive[i] = f[12 + i];
    }
    m->shininess = f[16];
    m->blend = (int)f[17];
    m->unlit = (int)f[18];
    m->alpha_mode = (int)f[19];
    m->has_ambient_color = f[20] != 0.0f;
    m->ambient_map_channel = f[21] != 0.0f ? 1 : 0;
    m->ambient_map_strength = f[22];
    m->ambient_map_uv = f[23] != 0.0f ? 1 : 0;
    m->toon_threshold = f[24];
    m->toon_softness = f[25];
    m->toon_enabled = f[26] != 0.0f;
    if (maps) {
        m->ambient_map = (uint64_t)maps[0];
        m->diffuse_map = (uint64_t)maps[1];
        m->specular_map = (uint64_t)maps[2];
        m->emissive_map = (uint64_t)maps[3];
        m->alpha_mask = (uint64_t)maps[4];
    }
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_set_point_light(int slot, int enabled,
                                                     float px, float py,
                                                     float pz, float r, float g,
                                                     float b, float a,
                                                     float range) {
    (void)a; /* alpha ignored by lighting */
    if (!enabled) {
        efx_render_set_point_light(slot, NULL);
        return;
    }
    efx_point_light l;
    memset(&l, 0, sizeof(l));
    l.enabled = 1;
    l.pos[0] = px; l.pos[1] = py; l.pos[2] = pz;
    l.color[0] = r; l.color[1] = g; l.color[2] = b; l.color[3] = 1;
    l.range = range;
    efx_render_set_point_light(slot, &l);
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_set_directional_light(int enabled,
                                                           float dx, float dy,
                                                           float dz, float r,
                                                           float g, float b,
                                                           float a) {
    (void)a;
    if (!enabled) {
        efx_render_set_directional_light(NULL);
        return;
    }
    efx_dir_light l;
    memset(&l, 0, sizeof(l));
    l.enabled = 1;
    l.dir[0] = dx; l.dir[1] = dy; l.dir[2] = dz;
    l.color[0] = r; l.color[1] = g; l.color[2] = b; l.color[3] = 1;
    efx_render_set_directional_light(&l);
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_set_ambient_light(int enabled, float r,
                                                        float g, float b,
                                                        float a) {
    (void)a; /* alpha ignored by lighting */
    if (!enabled) {
        efx_render_set_ambient_light(NULL);
        return;
    }
    float c[4] = {r, g, b, 1.0f};
    efx_render_set_ambient_light(c);
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_set_fog(int enabled, int mode, float r,
                                             float g, float b, float a,
                                             float near_z, float far_z,
                                             float density) {
    (void)a; /* alpha ignored by fog */
    if (!enabled) {
        efx_render_set_fog(NULL);
        return;
    }
    efx_fog f;
    memset(&f, 0, sizeof(f));
    f.enabled = 1;
    f.mode = mode;
    f.color[0] = r; f.color[1] = g; f.color[2] = b; f.color[3] = 1;
    f.near_z = near_z;
    f.far_z = far_z;
    f.density = density;
    efx_render_set_fog(&f);
}

EMSCRIPTEN_KEEPALIVE void efx_bridge_set_shadows(int enabled) {
    efx_render_set_shadows(enabled != 0);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_mesh_set_material(double handle, int index,
                                                      const float *mat,
                                                      const double *maps,
                                                      int has) {
    efx_material m;
    if (has) {
        bridge_mat_from_wire(&m, mat, maps);
    } else {
        efx_material_default(&m);
    }
    return efx_render_mesh_set_material((uint64_t)handle, index,
                                        has ? &m : NULL, has);
}

EMSCRIPTEN_KEEPALIVE int efx_bridge_meshdata_set_material(int id, int index,
                                                          const float *mat,
                                                          const double *maps,
                                                          int has) {
    wmd_slot *s = wmd_get(id);
    if (!s || !s->alive || !s->md) {
        return -1;
    }
    efx_material m;
    if (has) {
        bridge_mat_from_wire(&m, mat, maps);
    } else {
        efx_material_default(&m);
    }
    efx_meshdata_set_material(s->md, index, has ? &m : NULL, has);
    return 0;
}

