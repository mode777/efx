#include "render_internal.h"

render_state R;

void efx_render_install_sink(const efx_render_sink *sink) {
    R.sink = sink;
}

void efx_render_set_viewport(int w, int h) {
    R.viewport_w = w;
    R.viewport_h = h;
}

void efx_render_viewport(int *out_w, int *out_h) {
    if (out_w) *out_w = R.viewport_w;
    if (out_h) *out_h = R.viewport_h;
}

/* documented defaults apply once, lazily — the script configures state
   at eval time, before the GPU sink exists, and installing the sink must
   not wipe that configuration */
static int state_ready;

static const efx_camera2d DEFAULT_CAMERA2D = {.zoom = 1.0f};
static const efx_camera3d DEFAULT_CAMERA3D = {
    .pos = {0.0f, 0.0f, 1.0f}, .fov = 60.0f, .near_z = 0.1f, .far_z = 100.0f};
static const efx_material DEFAULT_MATERIAL = {
    .ambient = {0.0f, 0.0f, 0.0f, 1.0f},
    .diffuse = {1.0f, 1.0f, 1.0f, 1.0f},
    .specular = {0.0f, 0.0f, 0.0f, 1.0f},
    .emissive = {0.0f, 0.0f, 0.0f, 1.0f},
    .shininess = 32.0f,
    .blend = EFX_BLEND_INHERIT,
    .unlit = 0,
    .alpha_mode = EFX_ALPHA_OPAQUE,
    .has_ambient_color = 0,
    .ambient_map_channel = 0,
    .ambient_map_strength = 1.0f,
    .ambient_map_uv = 0,
    .toon_threshold = 0.5f,
    .toon_softness = 0.05f,
    .toon_enabled = 0};

static void apply_default_state(void) {
    R.camera = DEFAULT_CAMERA2D;
    R.camera3d = DEFAULT_CAMERA3D;
    R.camera3d_set = 0;
    memset(&R.lights, 0, sizeof(R.lights)); /* every light disabled */
    memset(&R.fog, 0, sizeof(R.fog));       /* fog disabled */
    R.shadows_enabled = 0;                  /* directional shadows disabled */
    R.clear_color[0] = 0.0f;
    R.clear_color[1] = 0.0f;
    R.clear_color[2] = 0.0f;
    R.clear_color[3] = 1.0f;
    R.blend = EFX_BLEND_ALPHA;
    R.clip_active = 0;
    R.viewport3d_active = 0; /* persistent layout state, reset on game swap */
    palette_reset_defaults(); /* palette table resets on game swap */
}

void ensure_state(void) {
    if (state_ready) {
        return;
    }
    apply_default_state();
    state_ready = 1;
}

void efx_material_default(efx_material *m) {
    if (m) {
        *m = DEFAULT_MATERIAL;
    }
}

void efx_render_reset_state(void) {
    apply_default_state();
    post_reset();
}

void efx_render_set_camera(const efx_camera2d *cam) {
    ensure_state();
    if (cam) {
        R.camera = *cam;
    }
}

void efx_render_set_camera3d(const efx_camera3d *cam) {
    ensure_state();
    if (cam) {
        R.camera3d = *cam;
        R.camera3d_set = 1;
    }
}

void efx_render_camera3d(float out_pos[3], float out_target[3], float *out_fov,
                         float *out_near, float *out_far) {
    ensure_state();
    if (out_pos) {
        out_pos[0] = R.camera3d.pos[0];
        out_pos[1] = R.camera3d.pos[1];
        out_pos[2] = R.camera3d.pos[2];
    }
    if (out_target) {
        out_target[0] = R.camera3d.target[0];
        out_target[1] = R.camera3d.target[1];
        out_target[2] = R.camera3d.target[2];
    }
    if (out_fov) *out_fov = R.camera3d.fov;
    if (out_near) *out_near = R.camera3d.near_z;
    if (out_far) *out_far = R.camera3d.far_z;
}

/* current 2D frame extent (the most recent setCamera2D frame; 0 = default) —
 * the frame driver publishes it to the input module each frame */
void efx_render_frame_extent(float *out_w, float *out_h) {
    ensure_state();
    if (out_w) {
        *out_w = R.camera.frame_w;
    }
    if (out_h) {
        *out_h = R.camera.frame_h;
    }
}

/* the active rendering surface extent (viewport) */
void efx_render_viewport_size(int *out_w, int *out_h) {
    ensure_state();
    if (out_w) {
        *out_w = R.viewport_w;
    }
    if (out_h) {
        *out_h = R.viewport_h;
    }
}

/* whether a 3D camera was ever set (screenRay's state guard) */
int efx_render_camera3d_active(void) {
    ensure_state();
    return R.camera3d_set;
}

/* ---- mesh frustum culling (add-mesh-frustum-culling, ADR 0065) ----
 * Fail-open by contract: the test only ever says "cull" for a box it can
 * prove fully outside one frustum plane; any degenerate or non-finite state
 * keeps the draw. */

#include <float.h>

/* world-space AABB of the local bounds box transformed by the model matrix
 * (8 corners, w-divide). Returns 0 on any non-finite or near-zero w
 * (projective/degenerate matrix) — the caller keeps the draw. */
static int mesh_world_box(const float m[16], const float bmin[3],
                          const float bmax[3], float out_min[3],
                          float out_max[3]) {
    float wmn[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
    float wmx[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    for (int i = 0; i < 8; i++) {
        float c[3] = {(i & 1) ? bmax[0] : bmin[0],
                      (i & 2) ? bmax[1] : bmin[1],
                      (i & 4) ? bmax[2] : bmin[2]};
        float w = m[3] * c[0] + m[7] * c[1] + m[11] * c[2] + m[15];
        if (w > -1e-6f && w < 1e-6f) {
            return 0;
        }
        float p[3] = {(m[0] * c[0] + m[4] * c[1] + m[8] * c[2] + m[12]) / w,
                      (m[1] * c[0] + m[5] * c[1] + m[9] * c[2] + m[13]) / w,
                      (m[2] * c[0] + m[6] * c[1] + m[10] * c[2] + m[14]) / w};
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

/* 1 = the world box is fully outside at least one frustum plane (cull);
 * 0 = keep (inside, straddling, or any state the test cannot prove).
 * Planes use the same basis construction as efx_render_screen_ray
 * (forward = target - pos, right = fwd × worldUp, up = right × fwd);
 * aspect is the active rendering surface's (efx_render_surface_size). */
static int mesh_frustum_cull(const efx_camera3d *cam, float aspect,
                             const float bmin[3], const float bmax[3]) {
    float f[3] = {cam->target[0] - cam->pos[0], cam->target[1] - cam->pos[1],
                  cam->target[2] - cam->pos[2]};
    float fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (!(fl > 0.0f) || !isfinite(fl)) {
        return 0; /* degenerate camera: fail open */
    }
    f[0] /= fl; f[1] /= fl; f[2] /= fl;
    float r[3] = {-f[2], 0.0f, f[0]};
    float rl = sqrtf(r[0] * r[0] + r[2] * r[2]);
    if (!(rl > 0.0f) || !isfinite(rl)) {
        return 0; /* forward parallel to world up: fail open */
    }
    r[0] /= rl; r[2] /= rl;
    float u[3] = {r[1] * f[2] - r[2] * f[1],
                  r[2] * f[0] - r[0] * f[2],
                  r[0] * f[1] - r[1] * f[0]};
    if (!(cam->fov > 0.0f) || !isfinite(cam->fov) || !(aspect > 0.0f) ||
        !isfinite(aspect) || !(cam->near_z >= 0.0f) ||
        !isfinite(cam->near_z) || !(cam->far_z > cam->near_z) ||
        !isfinite(cam->far_z)) {
        return 0;
    }
    float t = tanf(cam->fov * DEG2RAD * 0.5f);
    float ts = t * aspect;
    if (!isfinite(t) || !isfinite(ts) || t <= 0.0f) {
        return 0;
    }
    /* planes: (n, d), inside = dot(n, p) + d >= 0 */
    float planes[6][4];
    const float dot_eye_f = f[0] * cam->pos[0] + f[1] * cam->pos[1] +
                            f[2] * cam->pos[2];
    /* near / far */
    planes[0][0] = f[0];  planes[0][1] = f[1];  planes[0][2] = f[2];
    planes[0][3] = -(dot_eye_f + cam->near_z);
    planes[1][0] = -f[0]; planes[1][1] = -f[1]; planes[1][2] = -f[2];
    planes[1][3] = dot_eye_f + cam->far_z;
    /* left (n = r + f·ts) / right (n = f·ts − r), normalized */
    float nrm[3] = {r[0] + f[0] * ts, r[1] + f[1] * ts, r[2] + f[2] * ts};
    float nl = sqrtf(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
    if (!(nl > 0.0f) || !isfinite(nl)) return 0;
    planes[2][0] = nrm[0] / nl; planes[2][1] = nrm[1] / nl;
    planes[2][2] = nrm[2] / nl;
    planes[2][3] = -(planes[2][0] * cam->pos[0] + planes[2][1] * cam->pos[1] +
                     planes[2][2] * cam->pos[2]);
    nrm[0] = f[0] * ts - r[0]; nrm[1] = f[1] * ts - r[1]; nrm[2] = f[2] * ts - r[2];
    nl = sqrtf(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
    if (!(nl > 0.0f) || !isfinite(nl)) return 0;
    planes[3][0] = nrm[0] / nl; planes[3][1] = nrm[1] / nl;
    planes[3][2] = nrm[2] / nl;
    planes[3][3] = -(planes[3][0] * cam->pos[0] + planes[3][1] * cam->pos[1] +
                     planes[3][2] * cam->pos[2]);
    /* top (n = f·t − u) / bottom (n = u + f·t), normalized */
    nrm[0] = f[0] * t - u[0]; nrm[1] = f[1] * t - u[1]; nrm[2] = f[2] * t - u[2];
    nl = sqrtf(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
    if (!(nl > 0.0f) || !isfinite(nl)) return 0;
    planes[4][0] = nrm[0] / nl; planes[4][1] = nrm[1] / nl;
    planes[4][2] = nrm[2] / nl;
    planes[4][3] = -(planes[4][0] * cam->pos[0] + planes[4][1] * cam->pos[1] +
                     planes[4][2] * cam->pos[2]);
    nrm[0] = u[0] + f[0] * t; nrm[1] = u[1] + f[1] * t; nrm[2] = u[2] + f[2] * t;
    nl = sqrtf(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
    if (!(nl > 0.0f) || !isfinite(nl)) return 0;
    planes[5][0] = nrm[0] / nl; planes[5][1] = nrm[1] / nl;
    planes[5][2] = nrm[2] / nl;
    planes[5][3] = -(planes[5][0] * cam->pos[0] + planes[5][1] * cam->pos[1] +
                     planes[5][2] * cam->pos[2]);
    /* p-vertex test per plane with early-out */
    for (int i = 0; i < 6; i++) {
        const float *n = planes[i];
        float px = n[0] >= 0.0f ? bmax[0] : bmin[0];
        float py = n[1] >= 0.0f ? bmax[1] : bmin[1];
        float pz = n[2] >= 0.0f ? bmax[2] : bmin[2];
        float dist = n[0] * px + n[1] * py + n[2] * pz + planes[i][3];
        if (!isfinite(dist)) {
            return 0;
        }
        if (dist < 0.0f) {
            return 1; /* entirely beyond this plane */
        }
    }
    return 0;
}

/* world-space ray through a screen point under the current 3D camera
 * (screenRay, script-api-ergonomics). `sx, sy` are frame pixels within
 * `extent_w × extent_h` (top-left origin, y down). rc 0 ok; -1 no 3D camera;
 * -2 degenerate camera or extent. */
int efx_render_screen_ray(double sx, double sy, double extent_w,
                          double extent_h, float out_origin[3],
                          float out_dir[3]) {
    if (!R.camera3d_set) {
        return -1;
    }
    if (!(extent_w > 0) || !(extent_h > 0)) {
        return -2;
    }
    /* camera basis: forward/target, world-up right/up (matches setCamera3D) */
    const double px = R.camera3d.pos[0], py = R.camera3d.pos[1],
                 pz = R.camera3d.pos[2];
    double f[3] = {R.camera3d.target[0] - px, R.camera3d.target[1] - py,
                   R.camera3d.target[2] - pz};
    double fl = sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    if (!(fl > 0)) {
        return -2;
    }
    f[0] /= fl; f[1] /= fl; f[2] /= fl;
    /* right = normalize(fwd × worldUp) — the screen-right basis vector */
    double r[3] = {-f[2], 0, f[0]};
    double rl = sqrt(r[0] * r[0] + r[2] * r[2]);
    if (!(rl > 0)) {
        return -2; /* forward is parallel to world up */
    }
    r[0] /= rl; r[2] /= rl;
    /* up = right × fwd */
    double u[3] = {r[1] * f[2] - r[2] * f[1],
                   r[2] * f[0] - r[0] * f[2],
                   r[0] * f[1] - r[1] * f[0]};
    /* Map the frame point to the active surface, then into the live 3D
       viewport (or the full surface). The projection aspect is the resolved
       viewport's surface aspect, matching the rendered 3D geometry. */
    efx_viewport3d vp;
    efx_render_viewport3d_at(&vp, (float)extent_w, (float)extent_h);
    if (vp.w <= 0 || vp.h <= 0) {
        return -3; /* empty viewport: no visible 3D region */
    }
    int sw = 0, sh = 0;
    efx_render_surface_size(&sw, &sh);
    if (sw <= 0 || sh <= 0) {
        /* headless: the frame is the mapping space (same fallback as the
           viewport resolver) */
        sw = (int)extent_w;
        sh = (int)extent_h;
    }
    if (sw <= 0 || sh <= 0) {
        return -2;
    }
    const double surface_x = sx * (double)sw / extent_w;
    const double surface_y = sy * (double)sh / extent_h;
    const double nx = R.viewport3d_active
                          ? (surface_x - (double)vp.x) / (double)vp.w * 2.0 - 1.0
                          : (surface_x / (double)sw) * 2.0 - 1.0;
    const double ny = R.viewport3d_active
                          ? 1.0 - (surface_y - (double)vp.y) / (double)vp.h * 2.0
                          : 1.0 - (surface_y / (double)sh) * 2.0;
    const double aspect = vp.aspect;
    const double t = tan(R.camera3d.fov * (3.141592653589793 / 180.0) / 2.0);
    double d[3] = {f[0] + r[0] * nx * t * aspect + u[0] * ny * t,
                   f[1] + r[1] * nx * t * aspect + u[1] * ny * t,
                   f[2] + r[2] * nx * t * aspect + u[2] * ny * t};
    double dl = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(dl > 0)) {
        return -2;
    }
    out_origin[0] = (float)px; out_origin[1] = (float)py;
    out_origin[2] = (float)pz;
    out_dir[0] = (float)(d[0] / dl); out_dir[1] = (float)(d[1] / dl);
    out_dir[2] = (float)(d[2] / dl);
    return 0;
}

void efx_render_set_clear_color(const float rgba[4]) {
    ensure_state();
    if (rgba) {
        for (int i = 0; i < 4; i++) {
            R.clear_color[i] = rgba[i];
        }
    }
}

void efx_render_set_point_light(int slot, const efx_point_light *light) {
    ensure_state();
    if (slot < 0 || slot >= EFX_MAX_POINT_LIGHTS) {
        return;
    }
    if (!light || !light->enabled) {
        R.lights.points[slot].enabled = 0;
        return;
    }
    R.lights.points[slot] = *light;
    R.lights.points[slot].enabled = 1;
}

void efx_render_set_directional_light(const efx_dir_light *light) {
    ensure_state();
    if (!light || !light->enabled) {
        R.lights.directional.enabled = 0;
        return;
    }
    R.lights.directional = *light;
    R.lights.directional.enabled = 1;
}

void efx_render_set_ambient_light(const float rgba[4]) {
    ensure_state();
    for (int i = 0; i < 4; i++) {
        R.lights.ambient[i] = rgba ? rgba[i] : 0.0f;
    }
}

void efx_render_lights(efx_light_set *out) {
    ensure_state();
    if (out) {
        *out = R.lights;
    }
}

void efx_render_set_fog(const efx_fog *fog) {
    ensure_state();
    if (!fog || !fog->enabled) {
        R.fog.enabled = 0;
        return;
    }
    R.fog = *fog;
    R.fog.enabled = 1;
}

void efx_render_fog(efx_fog *out) {
    ensure_state();
    if (out) {
        *out = R.fog;
    }
}

void efx_render_set_shadows(int enabled) {
    ensure_state();
    R.shadows_enabled = enabled ? 1 : 0;
}

int efx_render_shadows(void) {
    ensure_state();
    return R.shadows_enabled;
}

void efx_render_clear_color(float out_rgba[4]) {
    ensure_state();
    for (int i = 0; i < 4; i++) {
        out_rgba[i] = R.clear_color[i];
    }
}

int efx_render_set_blend(int mode) {
    ensure_state();
    if (mode < EFX_BLEND_ALPHA || mode > EFX_BLEND_SUBTRACTIVE) {
        return -1;
    }
    R.blend = mode;
    return 0;
}

/* F17: the prelude owns the script-visible validation; this is the
 * marshal-only guard shared by the desktop and web wires. */
int efx_render_set_clip_rect(int active, float x, float y, float w, float h) {
    ensure_state();
    if (!active) {
        R.clip_active = 0;
        return EFX_RENDER_OK;
    }
    if (!isfinite(x) || !isfinite(y) || !isfinite(w) || !isfinite(h) ||
        w < 0.0f || h < 0.0f) {
        return EFX_RENDER_ERR_ARG;
    }
    R.clip_active = 1;
    R.clip_rect[0] = x;
    R.clip_rect[1] = y;
    R.clip_rect[2] = w;
    R.clip_rect[3] = h;
    return EFX_RENDER_OK;
}

/* F18: persistent 3D viewport. The prelude owns script validation. */
int efx_render_set_viewport3d(int active, float x, float y, float w, float h) {
    ensure_state();
    if (!active) {
        R.viewport3d_active = 0;
        return EFX_RENDER_OK;
    }
    if (!isfinite(x) || !isfinite(y) || !isfinite(w) || !isfinite(h) ||
        w < 0.0f || h < 0.0f) {
        return EFX_RENDER_ERR_ARG;
    }
    R.viewport3d_active = 1;
    R.viewport3d_rect[0] = x;
    R.viewport3d_rect[1] = y;
    R.viewport3d_rect[2] = w;
    R.viewport3d_rect[3] = h;
    return EFX_RENDER_OK;
}

/* F18: map the frame-space viewport to the active surface with the same
 * half-pixel/pixel-center rule as the F17 clip. The integer rect's aspect is
 * what the 3D projection and culling use. */
void efx_render_viewport3d_at(efx_viewport3d *out, float fw, float fh) {
    ensure_state();
    if (!out) {
        return;
    }
    int sw = 0, sh = 0;
    efx_render_surface_size(&sw, &sh);
    if (!(fw > 0.0f) || !(fh > 0.0f)) {
        memset(out, 0, sizeof(*out));
        out->aspect = 0.0f;
        return;
    }
    if (sw <= 0 || sh <= 0) {
        /* headless run mode: no rendering surface; the frame is the mapping
           space, so viewport-relative queries and record snapshots still have
           a defined 1:1 interpretation */
        sw = (int)fw;
        sh = (int)fh;
    }
    if (!R.viewport3d_active) {
        out->x = 0;
        out->y = 0;
        out->w = sw;
        out->h = sh;
        out->aspect = (float)sw / (float)sh;
        return;
    }
    double sx = (double)sw / (double)fw;
    double sy = (double)sh / (double)fh;
    double x0 = ceil((double)R.viewport3d_rect[0] * sx - 0.5);
    double x1 = ceil(((double)R.viewport3d_rect[0] +
                      (double)R.viewport3d_rect[2]) * sx - 0.5);
    double y0 = ceil((double)R.viewport3d_rect[1] * sy - 0.5);
    double y1 = ceil(((double)R.viewport3d_rect[1] +
                      (double)R.viewport3d_rect[3]) * sy - 0.5);
    if (x0 < 0.0) x0 = 0.0;
    if (y0 < 0.0) y0 = 0.0;
    if (x0 > (double)sw) x0 = (double)sw;
    if (y0 > (double)sh) y0 = (double)sh;
    if (x1 < 0.0) x1 = 0.0;
    if (y1 < 0.0) y1 = 0.0;
    if (x1 > (double)sw) x1 = (double)sw;
    if (y1 > (double)sh) y1 = (double)sh;
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    out->x = (int)x0;
    out->y = (int)y0;
    out->w = (int)(x1 - x0);
    out->h = (int)(y1 - y0);
    out->aspect = (out->w > 0 && out->h > 0)
                      ? (float)out->w / (float)out->h
                      : 0.0f;
}

void efx_render_viewport3d(efx_viewport3d *out) {
    float fw = 0.0f, fh = 0.0f;
    efx_render_frame_extent(&fw, &fh);
    if (!(fw > 0.0f) || !(fh > 0.0f)) {
        int sw = 0, sh = 0;
        efx_render_surface_size(&sw, &sh);
        fw = (float)sw;
        fh = (float)sh;
    }
    efx_render_viewport3d_at(out, fw, fh);
}

efx_affine efx_affine_mul(efx_affine f, efx_affine g) {
    efx_affine r;
    r.a = f.a * g.a + f.c * g.b;
    r.b = f.b * g.a + f.d * g.b;
    r.c = f.a * g.c + f.c * g.d;
    r.d = f.b * g.c + f.d * g.d;
    r.tx = f.a * g.tx + f.c * g.ty + f.tx;
    r.ty = f.b * g.tx + f.d * g.ty + f.ty;
    return r;
}

/* world -> frame; zoom and rotation pivot on the frame center (x,y is the
 * world point shown at the frame center). Standard rotation matrices read
 * as clockwise in the y-down frame. */
efx_affine efx_camera_matrix(const efx_camera2d *cam, float fw, float fh) {
    float t = cam->rotation * DEG2RAD;
    float cs = cosf(t) * cam->zoom;
    float sn = sinf(t) * cam->zoom;
    efx_affine v;
    v.a = cs;
    v.b = sn;
    v.c = -sn;
    v.d = cs;
    float cx = fw * 0.5f;
    float cy = fh * 0.5f;
    v.tx = cx - (v.a * cam->x + v.c * cam->y);
    v.ty = cy - (v.b * cam->x + v.d * cam->y);
    return v;
}

/* local -> world; corner-anchored placement, rotation/scale pivot on the
 * caller-provided point (quad-local, relative to the quad top-left; the
 * legacy center pivot is origin = size/2) */
efx_affine efx_quad_matrix(float x, float y,
                           float origin_x, float origin_y,
                           float rotation_deg, float scale) {
    float t = rotation_deg * DEG2RAD;
    float cs = cosf(t) * scale;
    float sn = sinf(t) * scale;
    efx_affine m;
    m.a = cs;
    m.b = sn;
    m.c = -sn;
    m.d = cs;
    float px = x + origin_x;
    float py = y + origin_y;
    m.tx = px - (m.a * origin_x + m.c * origin_y);
    m.ty = py - (m.b * origin_x + m.d * origin_y);
    return m;
}

/* ------------------------------------------------------------- records */

void color_or_white(float out[4], const float color[4]) {
    for (int i = 0; i < 4; i++) {
        out[i] = color ? color[i] : 1.0f;
    }
}

/* sort key = record index: playback order equals record order */
int record_push(efx_record *rec) {
    rec->target = R.active_target;
    rec->sort_key = (uint32_t)R.record_count;
    if (R.budget_used + sizeof(efx_record) >
        EFX_RENDER_RECORD_BUDGET_BYTES) {
        return EFX_RENDER_ERR_BUDGET;
    }
    if (R.record_count >= R.record_cap) {
        if (!pool_grow((void **)&R.records, &R.record_cap, R.record_count + 1,
                       sizeof(efx_record), 256)) {
            return EFX_RENDER_ERR_NOMEM;
        }
    }
    R.records[R.record_count++] = *rec;
    R.budget_used += sizeof(efx_record);
    return EFX_RENDER_OK;
}

/* current 2D frame extent and world->frame view (the active render target
 * plays the window's role when no explicit frame is set) */
static void current_2d_view(efx_affine *view, float *out_fw, float *out_fh) {
    int surf_w = 0, surf_h = 0;
    efx_render_surface_size(&surf_w, &surf_h);
    float fw = R.camera.frame_w > 0.0f
                   ? R.camera.frame_w
                   : (float)(surf_w ? surf_w : 640);
    float fh = R.camera.frame_h > 0.0f
                   ? R.camera.frame_h
                   : (float)(surf_h ? surf_h : 480);
    float cx = R.camera.frame_w > 0.0f ? R.camera.x : fw * 0.5f;
    float cy = R.camera.frame_h > 0.0f ? R.camera.y : fh * 0.5f;

    efx_camera2d cam = R.camera;
    cam.x = cx;
    cam.y = cy;
    *view = efx_camera_matrix(&cam, fw, fh);
    if (out_fw) {
        *out_fw = fw;
    }
    if (out_fh) {
        *out_fh = fh;
    }
}

/* F17: resolve the frame-space clip to the surface-pixel scissor for one
 * record. A surface pixel is kept when its center maps inside the half-open
 * frame-space rectangle, hence the -0.5 in the ceil() bounds. The active
 * rendering surface (window, implicit post target, or user render target)
 * supplies the scale. With no clip the bounds are the full surface. */
static void resolve_clip(int out[4], float fw, float fh) {
    int sw = 0, sh = 0;
    efx_render_surface_size(&sw, &sh);
    int x = 0, y = 0, w = sw > 0 ? sw : 0, h = sh > 0 ? sh : 0;
    if (R.clip_active && fw > 0.0f && fh > 0.0f && sw > 0 && sh > 0) {
        double sx = (double)sw / (double)fw;
        double sy = (double)sh / (double)fh;
        double x0 = ceil((double)R.clip_rect[0] * sx - 0.5);
        double x1 = ceil(((double)R.clip_rect[0] + (double)R.clip_rect[2]) *
                             sx - 0.5);
        double y0 = ceil((double)R.clip_rect[1] * sy - 0.5);
        double y1 = ceil(((double)R.clip_rect[1] + (double)R.clip_rect[3]) *
                             sy - 0.5);
        if (x0 < 0.0) x0 = 0.0;
        if (y0 < 0.0) y0 = 0.0;
        if (x0 > (double)sw) x0 = (double)sw;
        if (y0 > (double)sh) y0 = (double)sh;
        if (x1 < 0.0) x1 = 0.0;
        if (y1 < 0.0) y1 = 0.0;
        if (x1 > (double)sw) x1 = (double)sw;
        if (y1 > (double)sh) y1 = (double)sh;
        if (x1 < x0) x1 = x0;
        if (y1 < y0) y1 = y0;
        x = (int)x0;
        y = (int)y0;
        w = (int)(x1 - x0);
        h = (int)(y1 - y0);
    }
    out[0] = x;
    out[1] = y;
    out[2] = w;
    out[3] = h;
}

static uint32_t pack_rgba(const float c[4]) {
    uint32_t r = (uint32_t)(c[0] * 255.0f + 0.5f);
    uint32_t g = (uint32_t)(c[1] * 255.0f + 0.5f);
    uint32_t b = (uint32_t)(c[2] * 255.0f + 0.5f);
    uint32_t a = (uint32_t)(c[3] * 255.0f + 0.5f);
    return (a << 24) | (b << 16) | (g << 8) | r;
}

int efx_render_quad(float x, float y, float w, float h, uint64_t texture,
                    const float color[4], float rotation_deg, float scale,
                    const float src_rect[4], int has_src,
                    float origin_x, float origin_y, int blend_override,
                    int palette) {
    ensure_state();
    float fw = 0, fh = 0;
    efx_affine view;
    current_2d_view(&view, &fw, &fh);
    efx_affine model = efx_quad_matrix(x, y, origin_x, origin_y,
                                       rotation_deg, scale);

    if (texture && texture == R.active_target) {
        /* feedback-loop guard (ADR 0028): a target is never sampled
           while it is the active attachment */
        return EFX_RENDER_ERR_FEEDBACK;
    }

    efx_record rec;
    memset(&rec, 0, sizeof(rec));
    rec.type = EFX_RECORD_QUAD;
    efx_quad_record *q = &rec.u.quad;
    q->m = efx_affine_mul(view, model);
    q->frame_w = fw;
    q->frame_h = fh;
    q->w = w;
    q->h = h;
    int clip[4];
    resolve_clip(clip, fw, fh);
    q->clip_x = clip[0];
    q->clip_y = clip[1];
    q->clip_w = clip[2];
    q->clip_h = clip[3];

    if (!texture) {
        texture = efx_render_white_texture();
        if (!texture) {
            return EFX_RENDER_ERR_SINK;
        }
    }
    q->texture = texture;
    {
        /* F5a texture coercion: the sampled source may be a Texture or a
           RenderTarget — resolve the size through the unified lookup */
        int tw = 0, th = 0;
        efx_render_sample_size(texture, &tw, &th);
        q->tw = (float)tw;
        q->th = (float)th;
    }

    if (has_src) {
        q->sx = src_rect[0];
        q->sy = src_rect[1];
        q->sw = src_rect[2];
        q->sh = src_rect[3];
    } else {
        q->sx = 0.0f;
        q->sy = 0.0f;
        q->sw = (float)q->tw;
        q->sh = (float)q->th;
    }
    color_or_white(q->color, color);
    q->blend = (uint8_t)(blend_override < 0 ? R.blend : blend_override);
    q->palette = (uint8_t)((palette < 0 || palette > 255) ? 0 : palette);
    return record_push(&rec);
}

/* record one flat-colored triangle batch. `xy` holds `vertex_count` 2D
 * frame-space positions (three per triangle); the current camera view is
 * applied at record time and the pack is stored in the frame vertex pool. */
int efx_render_shape_triangles(const float *xy, int vertex_count,
                               const float color[4], uint64_t texture,
                               int blend_override) {
    ensure_state();
    if (!xy || vertex_count <= 0 || (vertex_count % 3) != 0) {
        return EFX_RENDER_ERR_ARG;
    }
    if (!texture) {
        texture = efx_render_white_texture();
        if (!texture) {
            return EFX_RENDER_ERR_SINK;
        }
    }
    if (texture == R.active_target) {
        return EFX_RENDER_ERR_FEEDBACK;
    }
    size_t add = sizeof(efx_record) +
                 (size_t)vertex_count * sizeof(efx_shape_vertex);
    if (R.budget_used + add > EFX_RENDER_RECORD_BUDGET_BYTES) {
        return EFX_RENDER_ERR_BUDGET;
    }
    int need = R.shape_vertex_count + vertex_count;
    if (need < R.shape_vertex_count) {
        return EFX_RENDER_ERR_BUDGET;
    }
    if (!pool_grow((void **)&R.shape_vertices, &R.shape_vertex_cap, need,
                   sizeof(efx_shape_vertex), 256)) {
        return EFX_RENDER_ERR_NOMEM;
    }

    float fw = 0, fh = 0;
    efx_affine view;
    current_2d_view(&view, &fw, &fh);
    float c[4];
    color_or_white(c, color);
    uint32_t rgba = pack_rgba(c);
    int first = R.shape_vertex_count;
    for (int i = 0; i < vertex_count; i++) {
        float x = xy[(size_t)i * 2];
        float y = xy[(size_t)i * 2 + 1];
        if (!isfinite(x) || !isfinite(y)) {
            return EFX_RENDER_ERR_ARG;
        }
        efx_shape_vertex *v = &R.shape_vertices[first + i];
        v->x = view.a * x + view.c * y + view.tx;
        v->y = view.b * x + view.d * y + view.ty;
        v->rgba = rgba;
    }

    efx_record rec;
    memset(&rec, 0, sizeof(rec));
    rec.type = EFX_RECORD_TRIANGLES;
    efx_triangles_record *t = &rec.u.triangles;
    t->first_vertex = first;
    t->vertex_count = vertex_count;
    t->frame_w = fw;
    t->frame_h = fh;
    t->texture = texture;
    t->blend = (uint8_t)(blend_override < 0 ? R.blend : blend_override);
    int clip[4];
    resolve_clip(clip, fw, fh);
    t->clip_x = clip[0];
    t->clip_y = clip[1];
    t->clip_w = clip[2];
    t->clip_h = clip[3];
    int rc = record_push(&rec);
    if (rc != EFX_RENDER_OK) {
        return rc;
    }
    R.shape_vertex_count = need;
    R.budget_used += (size_t)vertex_count * sizeof(efx_shape_vertex);
    return EFX_RENDER_OK;
}

const efx_shape_vertex *efx_render_shape_vertices(int *count) {
    if (count) {
        *count = R.shape_vertex_count;
    }
    return R.shape_vertices;
}

int efx_render_mesh(uint64_t mesh, const float transform[16],
                    const float color[4], int skinned, int depth_write,
                    int cull) {
    ensure_state();
    if (!mesh || !efx_render_mesh_alive(mesh)) {
        return EFX_RENDER_ERR_HANDLE;
    }
    if (skinned && !efx_render_mesh_skinned(mesh)) {
        return EFX_RENDER_ERR_RIG;
    }
    /* feedback-loop guard (ADR 0028): a mesh draw samples its bound
       maps — none of them may be the target being drawn into */
    if (R.active_target) {
        int surfaces = efx_render_mesh_surface_count(mesh);
        for (int i = 0; i < surfaces; i++) {
            efx_material mat;
            efx_render_mesh_surface_material(mesh, i, &mat);
            const uint64_t maps[5] = {mat.ambient_map, mat.diffuse_map,
                                      mat.specular_map, mat.emissive_map,
                                      mat.alpha_mask};
            for (int k = 0; k < 5; k++) {
                if (maps[k] && maps[k] == R.active_target) {
                    return EFX_RENDER_ERR_FEEDBACK;
                }
            }
        }
    }
    efx_viewport3d viewport;
    efx_render_viewport3d(&viewport);
    if (R.viewport3d_active && (viewport.w <= 0 || viewport.h <= 0)) {
        return EFX_RENDER_OK; /* empty viewport: no visible 3D draw */
    }
    /* frustum culling (ADR 0065): skip the record entirely for a draw that
       is provably fully outside the active camera's view. Posed (skinned)
       draws bypass the test — bind-pose bounds do not describe posed
       geometry — and every ambiguous state keeps the draw (fail open). */
    if (cull && !skinned) {
        mesh_slot *ms = mesh_get(mesh);
        float bmin[3], bmax[3];
        memcpy(bmin, ms->bmin, sizeof(bmin));
        memcpy(bmax, ms->bmax, sizeof(bmax));
        /* inverted override box (min > max): degenerate bounds, fail open */
        int inverted = 0;
        for (int k = 0; k < 3; k++) {
            if (bmin[k] > bmax[k]) {
                inverted = 1;
            }
        }
        if (!inverted) {
            /* the draw's model matrix: the option transform, else identity
               (the record builds the same default below) */
            float ident[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            const float *model = transform ? transform : ident;
            float aspect = viewport.aspect;
            if (aspect > 0.0f && isfinite(aspect)) {
                float wmin[3], wmax[3];
                if (mesh_world_box(
                        model, bmin, bmax, wmin, wmax) &&
                    mesh_frustum_cull(&R.camera3d, aspect, wmin, wmax)) {
                    return EFX_RENDER_OK; /* culled: no record, no budget */
                }
            }
        }
    }
    efx_record rec;
    memset(&rec, 0, sizeof(rec));
    rec.type = EFX_RECORD_MESH;
    efx_mesh_record *mr = &rec.u.mesh;
    mr->mesh = mesh;
    for (int i = 0; i < 16; i++) {
        mr->transform[i] = transform ? transform[i] : 0.0f;
    }
    if (!transform) {
        mr->transform[0] = 1.0f;
        mr->transform[5] = 1.0f;
        mr->transform[10] = 1.0f;
        mr->transform[15] = 1.0f;
    }
    color_or_white(mr->color, color);
    mr->camera = R.camera3d;
    mr->viewport = viewport;
    mr->lights = R.lights;   /* value snapshot (ADR 0026) */
    mr->fog = R.fog;         /* value snapshot (ADR 0019) */
    mr->blend = (uint8_t)R.blend;
    {
        /* D4: resolve each surface's blend at record time — its material
           override when set, else the frame blend state — so a later
           setBlendMode or material rebind cannot change the record */
        int surfaces = efx_render_mesh_surface_count(mesh);
        for (int i = 0; i < surfaces && i < EFX_MESH_MAX_SURFACES; i++) {
            efx_material mat;
            int has = efx_render_mesh_surface_material(mesh, i, &mat);
            int b = (has && mat.blend >= 0) ? mat.blend : R.blend;
            mr->surface_blend[i] = (uint8_t)b;
            /* material-alpha-modes: the transparent-pass route is snapshotted
               like the blend, so a later rebind cannot change the record */
            mr->surface_alpha[i] =
                (uint8_t)(has ? mat.alpha_mode : EFX_ALPHA_OPAQUE);
        }
    }
    mr->skinned = skinned ? 1 : 0;
    mr->depth_write = depth_write ? 1 : 0;
    return record_push(&rec);
}

/* --------------------------------------------- F11 particles + billboards */
const efx_record *efx_render_records(int *count) {
    if (count) {
        *count = R.record_count;
    }
    return R.records;
}

const efx_draw_run *efx_render_runs(int *count) {
    /* batch consecutive same-texture, same-blend 2D records (quads and shape
       triangle batches); mesh/target/billboard/particle records break runs */
    static efx_draw_run *runs = NULL;
    static int run_cap = 0;
    int n = 0;
    for (int i = 0; i < R.record_count; i++) {
        efx_record *r = &R.records[i];
        int is_quad = r->type == EFX_RECORD_QUAD;
        int is_tri = r->type == EFX_RECORD_TRIANGLES;
        if (!is_quad && !is_tri) {
            continue;
        }
        uint64_t texture = is_quad ? r->u.quad.texture : r->u.triangles.texture;
        uint8_t blend = is_quad ? r->u.quad.blend : r->u.triangles.blend;
        int indexed = efx_render_texture_format(texture) ==
                      EFX_TEX_FORMAT_INDEXED8;
        uint8_t palette = (indexed && is_quad) ? r->u.quad.palette : 0;
        int cx = is_quad ? r->u.quad.clip_x : r->u.triangles.clip_x;
        int cy = is_quad ? r->u.quad.clip_y : r->u.triangles.clip_y;
        int cw = is_quad ? r->u.quad.clip_w : r->u.triangles.clip_w;
        int ch = is_quad ? r->u.quad.clip_h : r->u.triangles.clip_h;
        if (n > 0 && runs[n - 1].texture == texture &&
            runs[n - 1].blend == blend &&
            runs[n - 1].palette == palette &&
            runs[n - 1].clip_x == cx && runs[n - 1].clip_y == cy &&
            runs[n - 1].clip_w == cw && runs[n - 1].clip_h == ch &&
            runs[n - 1].start + runs[n - 1].count == i) {
            runs[n - 1].count++;
        } else {
            if (n >= run_cap) {
                if (!pool_grow((void **)&runs, &run_cap, n + 1,
                               sizeof(efx_draw_run), 64)) {
                    if (count) *count = 0;
                    return NULL;
                }
            }
            runs[n].start = i;
            runs[n].count = 1;
            runs[n].texture = texture;
            runs[n].blend = blend;
            runs[n].palette = palette;
            runs[n].clip_x = cx;
            runs[n].clip_y = cy;
            runs[n].clip_w = cw;
            runs[n].clip_h = ch;
            n++;
        }
    }
    if (count) {
        *count = n;
    }
    return runs;
}

const efx_billboard_run *efx_render_billboard_runs(int *count) {
    /* batch record-adjacent billboard records sharing texture, blend and
       depth-test setting (playback-quick-wins D1/D2); any intervening
       record of another kind breaks adjacency and the run */
    static efx_billboard_run *runs = NULL;
    static int run_cap = 0;
    int n = 0;
    for (int i = 0; i < R.record_count; i++) {
        efx_record *r = &R.records[i];
        if (r->type != EFX_RECORD_BILLBOARD) {
            continue;
        }
        int indexed = efx_render_texture_format(r->u.billboard.texture) ==
                      EFX_TEX_FORMAT_INDEXED8;
        uint8_t palette = indexed ? r->u.billboard.palette : 0;
        if (n > 0 && runs[n - 1].texture == r->u.billboard.texture &&
            runs[n - 1].blend == r->u.billboard.blend &&
            runs[n - 1].depth_test == r->u.billboard.depth_test &&
            runs[n - 1].palette == palette &&
            memcmp(&R.records[runs[n - 1].start].u.billboard.viewport,
                   &r->u.billboard.viewport,
                   sizeof(r->u.billboard.viewport)) == 0 &&
            runs[n - 1].start + runs[n - 1].count == i) {
            runs[n - 1].count++;
        } else {
            if (n >= run_cap) {
                if (!pool_grow((void **)&runs, &run_cap, n + 1,
                               sizeof(efx_billboard_run), 64)) {
                    if (count) *count = 0;
                    return NULL;
                }
            }
            runs[n].start = i;
            runs[n].count = 1;
            runs[n].texture = r->u.billboard.texture;
            runs[n].blend = r->u.billboard.blend;
            runs[n].depth_test = r->u.billboard.depth_test;
            runs[n].palette = palette;
            n++;
        }
    }
    if (count) {
        *count = n;
    }
    return runs;
}

/* playback-compatible mesh records: everything the instanced draw shares is
 * equal; transform and tint are the only per-instance values and are
 * deliberately ignored. Records are zero-initialized before recording, so
 * comparing the whole snapshot structs (including unused surface slots) is
 * deterministic. */
static int mesh_records_compatible(const efx_mesh_record *a,
                                   const efx_mesh_record *b) {
    return a->mesh == b->mesh && a->skinned == b->skinned &&
           a->depth_write == b->depth_write && a->blend == b->blend &&
           memcmp(&a->viewport, &b->viewport, sizeof(a->viewport)) == 0 &&
           memcmp(&a->camera, &b->camera, sizeof(a->camera)) == 0 &&
           memcmp(&a->lights, &b->lights, sizeof(a->lights)) == 0 &&
           memcmp(&a->fog, &b->fog, sizeof(a->fog)) == 0 &&
           memcmp(a->surface_blend, b->surface_blend,
                  sizeof(a->surface_blend)) == 0 &&
           memcmp(a->surface_alpha, b->surface_alpha,
                  sizeof(a->surface_alpha)) == 0;
}

const efx_mesh_run *efx_render_mesh_runs(int *count) {
    /* coalesce record-adjacent mesh records that share every playback state
       except transform/tint; runs of one stay on the per-record path. Any
       intervening record of another kind breaks adjacency. */
    static efx_mesh_run *runs = NULL;
    static int run_cap = 0;
    int n = 0;
    int i = 0;
    while (i < R.record_count) {
        efx_record *r = &R.records[i];
        if (r->type != EFX_RECORD_MESH) {
            i++;
            continue;
        }
        int start = i++;
        while (i < R.record_count && R.records[i].type == EFX_RECORD_MESH &&
               R.records[i].target == R.records[start].target &&
               mesh_records_compatible(&R.records[start].u.mesh,
                                       &R.records[i].u.mesh)) {
            i++;
        }
        int count_n = i - start;
        if (count_n >= 2) {
            if (n >= run_cap) {
                if (!pool_grow((void **)&runs, &run_cap, n + 1,
                               sizeof(efx_mesh_run), 64)) {
                    if (count) *count = 0;
                    return NULL;
                }
            }
            runs[n].start = start;
            runs[n].count = count_n;
            n++;
        }
    }
    if (count) {
        *count = n;
    }
    return runs;
}

void efx_render_begin_frame(void) {
    ensure_state();
    R.record_count = 0;
    R.budget_used = 0;
    R.shape_vertex_count = 0;
    R.active_target = 0; /* a new frame never inherits an open segment */
    /* blend and the 2D clip are frame-local render state: values set at load
       time must not leak into later frames (per-object overrides still win) */
    R.blend = EFX_BLEND_ALPHA;
    R.clip_active = 0;
}

void efx_render_end_frame(void) {
    /* release deferred meshes first: destroying a mesh releases its material
       map references, which may schedule texture/target releases for this
       frame; textures next, render targets last (they may have been queued
       by the mesh releases above) */
    if (R.sink && R.sink->destroy_mesh) {
        for (int i = 0; i < R.deferred_mesh_count; i++) {
            int idx = R.deferred_mesh[i];
            R.sink->destroy_mesh(R.sink->ud, R.meshes[idx].native);
            R.meshes[idx].native = NULL;
            mesh_materials_free(&R.meshes[idx]);
            R.meshes[idx].used = 0;
        }
    }
    R.deferred_mesh_count = 0;
    /* F11: release deferred particle systems before textures/targets — a
       system drop may release a texture it retained */
    for (int i = 0; i < R.deferred_ps_count; i++) {
        int idx = R.deferred_ps[i];
        ps_free_pool(&R.ps[idx]);
        R.ps[idx].used = 0;
    }
    R.deferred_ps_count = 0;
    if (R.sink && R.sink->destroy_texture) {
        for (int i = 0; i < R.deferred_tex_count; i++) {
            int idx = R.deferred_tex[i];
            R.sink->destroy_texture(R.sink->ud, R.slots[idx].native);
            R.slots[idx].native = NULL;
            R.slots[idx].bind_refs = 0;
            R.slots[idx].release_pending = 0;
            R.slots[idx].used = 0;
        }
    }
    R.deferred_tex_count = 0;
    if (R.sink && R.sink->destroy_render_target) {
        for (int i = 0; i < R.deferred_rt_count; i++) {
            int idx = R.deferred_rt[i];
            R.sink->destroy_render_target(R.sink->ud, R.targets[idx].native);
            R.targets[idx].native = NULL;
            R.targets[idx].bind_refs = 0;
            R.targets[idx].release_pending = 0;
            R.targets[idx].used = 0;
        }
    }
    R.deferred_rt_count = 0;
}

/* ------------------------------------------------------------- shutdown */

/* Shared teardown for shutdown and the in-place swap reset (ADR 0057):
 * release every registered GPU resource and free the arenas, then zero R and
 * the post state. `sink_shutdown` tells the sink it is going away (shutdown);
 * the reset path keeps the sink alive so the same sg context can keep
 * drawing. */
static void render_teardown_resources(int sink_shutdown) {
    if (R.sink) {
        for (int i = 0; i < R.slot_count; i++) {
            if (R.slots[i].used && R.slots[i].native) {
                R.sink->destroy_texture(R.sink->ud, R.slots[i].native);
            }
        }
        for (int i = 0; i < R.mesh_count; i++) {
            if (R.meshes[i].used && R.meshes[i].native &&
                R.sink->destroy_mesh) {
                R.sink->destroy_mesh(R.sink->ud, R.meshes[i].native);
            }
            pending_free(&R.meshes[i].pending);
            mesh_materials_free(&R.meshes[i]);
        }
        if (R.sink->destroy_render_target) {
            for (int i = 0; i < R.target_count; i++) {
                if (R.targets[i].used && R.targets[i].native) {
                    R.sink->destroy_render_target(R.sink->ud,
                                                  R.targets[i].native);
                }
            }
        }
        if (sink_shutdown && R.sink->shutdown) {
            R.sink->shutdown(R.sink->ud);
        }
    }
    free(R.slots);
    free(R.meshes);
    free(R.targets);
    for (int i = 0; i < R.ps_count; i++) {
        free(R.ps[i].parts);
        free(R.ps[i].views);
    }
    free(R.ps);
    free(R.deferred_ps);
    free(R.records);
    free(R.shape_vertices);
    free(R.deferred_tex);
    free(R.deferred_mesh);
    free(R.deferred_rt);
    memset(&R, 0, sizeof(R));
    post_clear();
}

void efx_render_shutdown(void) {
    render_teardown_resources(1);
    state_ready = 0;
}

void efx_render_reset(void) {
    /* In-place game swap (ADR 0057): drop every game-owned resource and
     * re-apply the documented defaults while keeping the installed GPU sink
     * (and the sg context/pipelines behind it) alive. The engine-owned white
     * texture is released too; the caller rebinds the pipeline
     * (efx_pipeline_rebind) to recreate it before the next draw. */
    const efx_render_sink *sink = R.sink;
    int vw = R.viewport_w;
    int vh = R.viewport_h;
    render_teardown_resources(0);
    R.sink = sink;
    R.viewport_w = vw;
    R.viewport_h = vh;
    apply_default_state();
    state_ready = 1;
}

/* ------------------------------------------------------- CPU lighting (F4a) */

