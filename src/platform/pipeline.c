/*
 * Sokol implementation of the render-module GPU sink: canned 2D quad
 * shader + 3D mesh shader (sokol-shdc generated, ADR 0015/0021), blend
 * pipeline variants, dynamic quad batching and indexed mesh playback
 * with depth (ADR 0021).
 */
#include "platform/pipeline.h"
#include "platform/backend.h"
#include "render/render.h"
#include "render/render_shadow.h"
#include "math/efx_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "sokol_gfx.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* interleaved quad/billboard vertex: pos(3f) uv(2f) color(ub4n) = 24 bytes.
 * z is the already-divided NDC depth: 0 for 2D quads (the `quad` pipeline
 * ignores it), a real perspective depth for billboards/particles (the
 * `billboard` pipeline depth-tests it). */
typedef struct {
    float x, y, z;
    float u, v;
    uint8_t r, g, b, a;
} pipe_vertex;

/* interleaved mesh vertex:
 * pos(3f) normal(3f) uv0(2f) uv1(2f) color(4f) = 56 bytes
 * All attribute slots are present; defaults are filled at upload.
 * The full 5-element layout matches the shader input signature exactly;
 * D3D11 CreateInputLayout returns E_INVALIDARG for partial coverage. */
typedef struct {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float u1, v1;
    float r, g, b, a;
} pipe_mesh_vertex;

/* one instanced mesh draw's per-copy data: the CPU-composed MVP and model
 * matrix plus the draw tint. normals are derived from the model matrix in
 * the instanced vertex shader. */
typedef struct {
    float mvp[16];
    float model[16];
    float tint[4];
} pipe_mesh_instance;

typedef struct {
    sg_image img;
    sg_view view;
    int w, h;         /* streaming updates size the mip-0 upload */
    int format;       /* EFX_TEX_FORMAT_* */
    int wrap, filter; /* F6b per-texture sampler state */
    int mipmaps;      /* F6e: image carries a generated mip chain */
} pipe_tex;

/* F5a offscreen render target: env-default color+depth attachments plus a
 * texture view over the color image (sampling a target = texture coercion,
 * ADR 0028) */
typedef struct {
    int w, h;
    sg_image color, depth;
    sg_view color_att, depth_att, color_tex;
} pipe_rt;

typedef struct {
    sg_buffer vbuf, ibuf;
    sg_buffer posed_vbuf; /* F7: transient posed vertex buffer (skinned only) */
    int has_posed;
    uint32_t posed_rev;   /* last uploaded pose revision */
    uint64_t posed_frame; /* frame sequence of the last transient upload */
    int index_count; /* 0 = non-indexed (draw vertex count) */
    int vertex_count;
} pipe_mesh_surface;

typedef struct {
    int surface_count;
    pipe_mesh_surface *surfaces;
} pipe_mesh;

/* transparent-pass entry (material-alpha-modes): one blend-mode surface
 * deferred out of the main sweep, replayed after it, sorted back-to-front
 * by the record origin's view-space z (ties by record order, then surface,
 * so the sort is total and deterministic) */
typedef struct pipe_trans_entry {
    int rec;     /* index into the frame's record array */
    int surface; /* surface index within the record's mesh */
    float z;     /* view-space z of the transform translation */
    int flip;    /* per-record winding flip (GL-family RT passes) */
} pipe_trans_entry;

/* post pass programs, indexed by POST_*; the count sizes the shader and
   pipeline tables in pipe_state */
enum {
    POST_COLOR = 0,
    POST_BLUR,
    POST_BRIGHT,
    POST_MIX,
    POST_COMPOSITE,
    POST_COPY,
    POST_DOWNSAMPLE,
    POST_PROG_COUNT
};

typedef struct {
    sg_image image;
    sg_buffer buffer;
    size_t offset;
    int x, y, w, h;
    int row_pitch;
} pipe_tex_upload;

typedef struct {
    sg_shader quad_shd;
    sg_pipeline quad_pip[3];
    sg_pipeline bill_pip[3]; /* F11: same shader/layout, depth test/no write */
    sg_shader quad_idx_shd;  /* indexed-texture palette lookup program */
    sg_pipeline quad_idx_pip[3];
    sg_pipeline bill_idx_pip[3];
    sg_shader mesh_shd;
    sg_pipeline mesh_pip[3][2];    /* [blend][depth write on/off] */
    sg_pipeline mesh_pip_cw[3][2]; /* GL-family RT passes: projection y-flip
                                      mirrors winding (F5a) */
    sg_shader mesh_inst_shd;       /* playback coalescing: instanced mesh */
    sg_pipeline mesh_inst_pip[3][2];
    sg_pipeline mesh_inst_pip_cw[3][2];
    sg_buffer inst_vbuf;           /* per-frame instance data (dynamic) */
    size_t inst_vbuf_size;
    pipe_mesh_instance *inst_scratch;
    int inst_scratch_cap;
    int *mesh_run_first;           /* per-run instance index in inst_scratch */
    int mesh_run_cap;
    /* directional shadow map (capacity `shadows`): engine-owned depth image,
       depth-only caster pipeline, comparison sampler, and the per-frame fit */
    sg_shader shadow_shd;
    sg_pipeline shadow_pip;
    sg_sampler shadow_smp;
    sg_image shadow_img;
    sg_view shadow_att;
    sg_view shadow_tex;
    sg_image shadow_dummy_img;
    sg_view shadow_dummy_tex;
    sg_view shadow_dummy_att;
    efx_shadow_fit shadow_fit;
    efx_shadow_bounds *casters;
    int caster_cap, caster_count;
    int shadow_valid; /* a fitted map was generated for this frame */
    /* F5b post passes: one shader + pipeline per pass type (uniform-driven,
       no permutations) */
    sg_shader post_shd[POST_PROG_COUNT];
    sg_pipeline post_pip[POST_PROG_COUNT];
    sg_sampler smp;
    sg_sampler smp_nearest; /* render-scale nearest blit */
    sg_sampler tex_smp[3][2][2]; /* F6b/F6e per-texture samplers, cached by
                                    (wrap, filter, mipmaps) */
    sg_view white_view; /* engine white texture, used for absent F4b maps */
    sg_buffer vbuf;
    size_t vbuf_size;       /* bytes; grown on demand (dynamic quad batch) */
    sg_buffer post_vbuf;    /* static fullscreen quad for post passes */
    /* staged persistent texture uploads: one reusable staging arena plus
       pending region copies flushed outside passes before playback */
    sg_buffer stage_buf;
    size_t stage_size;
    size_t stage_used;
    sg_buffer *stage_retired;
    int stage_retired_n, stage_retired_cap;
    pipe_tex_upload *uploads;
    int upload_n, upload_cap;
    uint64_t frame_seq;     /* increments once per playback call */
    pipe_vertex *scratch;
    int scratch_cap;
    int *run_first, *run_verts; /* per-run first vertex / vertex count */
    int run_cap;
    int *brun_first, *brun_verts; /* per-billboard-run first vertex / count */
    int brun_cap;
    int *rec_boff;  /* F11: per-record first vertex (billboard/particles) */
    int *rec_bcnt;  /* F11: per-record vertex count */
    int rec_cap;
    int installed;
    int depth_remap; /* D3D11/Metal: fold 0..1 depth range into MVP */
    int rt_flip;     /* GL-family: flip y when rendering into RTs (F5a) */
    sg_attachments default_atts; /* invalid id = swapchain (capture only) */
    sg_swapchain swapchain;      /* acquired once per frame and reused */
    int swapchain_valid;
    /* view-projection cache: consecutive mesh records usually share the
       camera snapshot, so recompose only when it (or the aspect) changes */
    int pv_valid;
    efx_camera3d pv_cam;
    float pv_aspect;
    int pv_flip;
    float pv[16];
    /* per-frame transparent side list; flushed (sorted + replayed) at every
       pass-segment boundary and at the end of the frame */
    pipe_trans_entry *trans;
    int trans_n, trans_cap;
} pipe_state;

static pipe_state P;

#define SOKOL_SHDC_IMPL
#include "shaders/quad.h" /* generated by sokol-shdc from shaders/quad.glsl (ADR 0021) */
#include "shaders/mesh.h" /* generated by sokol-shdc from shaders/mesh.glsl (ADR 0021) */
#include "shaders/shadow.h" /* generated by sokol-shdc from shaders/shadow.glsl */
#include "shaders/post.h" /* generated by sokol-shdc from shaders/post.glsl (F5b) */

/* fullscreen post vertex: NDC pos(2f) + uv(2f) */
typedef struct {
    float x, y, u, v;
} post_vertex;

#include "sokol_glue.h" /* sglue_swapchain + sglue_environment (impl in platform.c) */

/* F6e: number of mip levels for a full chain down to 1x1, driven by the
 * larger dimension (NPOT levels floor each step: max(1, n/2)) */
static int mip_level_count(int w, int h) {
    int n = w > h ? w : h;
    int count = 1;
    while (n > 1) {
        n >>= 1;
        count++;
    }
    return count;
}

#define PIPE_MAX_MIPMAPS 16

/* F6e: 2x2 box-filter a complete, tightly packed mip chain on the CPU
 * (deterministic across backends). The packed blob starts with level 0
 * copied from `rgba`, followed by each level in order. */
static size_t mip_chain_size(int w, int h, int levels) {
    size_t total = 0;
    int cw = w, ch = h;
    for (int l = 0; l < levels; l++) {
        total += (size_t)cw * (size_t)ch * 4u;
        cw = cw > 1 ? cw / 2 : 1;
        ch = ch > 1 ? ch / 2 : 1;
    }
    return total;
}

static void build_mip_chain(int w, int h, int levels, const uint8_t *rgba,
                            uint8_t *dst) {
    size_t off = (size_t)w * (size_t)h * 4u;
    memcpy(dst, rgba, off);
    const uint8_t *src = dst;
    int cw = w, ch = h;
    for (int l = 1; l < levels; l++) {
        int nw = cw > 1 ? cw / 2 : 1;
        int nh = ch > 1 ? ch / 2 : 1;
        uint8_t *out = dst + off;
        for (int y = 0; y < nh; y++) {
            for (int x = 0; x < nw; x++) {
                for (int c = 0; c < 4; c++) {
                    int sum = 0, cnt = 0;
                    for (int yy = y * 2; yy <= y * 2 + 1; yy++) {
                        if (yy >= ch) break;
                        for (int xx = x * 2; xx <= x * 2 + 1; xx++) {
                            if (xx >= cw) break;
                            sum += src[((size_t)yy * cw + xx) * 4 + c];
                            cnt++;
                        }
                    }
                    out[((size_t)y * nw + x) * 4 + c] =
                        (uint8_t)((sum + cnt / 2) / cnt);
                }
            }
        }
        src = out;
        cw = nw;
        ch = nh;
        off += (size_t)nw * (size_t)nh * 4u;
    }
}

static int stage_retire_add(sg_buffer buf) {
    if (P.stage_retired_n >= P.stage_retired_cap) {
        int ncap = P.stage_retired_cap ? P.stage_retired_cap * 2 : 8;
        sg_buffer *grown =
            realloc(P.stage_retired, (size_t)ncap * sizeof(*grown));
        if (!grown) {
            return 0;
        }
        P.stage_retired = grown;
        P.stage_retired_cap = ncap;
    }
    P.stage_retired[P.stage_retired_n++] = buf;
    return 1;
}

static void stage_destroy_retired(void) {
    for (int i = 0; i < P.stage_retired_n; i++) {
        sg_destroy_buffer(P.stage_retired[i]);
    }
    P.stage_retired_n = 0;
}

/* transient write for a frame-local vertex/instance buffer */
static void pipe_write_transient(sg_buffer buf, const void *ptr,
                                 size_t bytes) {
    if (buf.id == SG_INVALID_ID || !ptr || bytes == 0) {
        return;
    }
    sg_write_buffer_transient(&(sg_write_buffer_desc){
        .src.data = {.ptr = ptr, .size = bytes},
        .dst = {.buffer = buf, .offset = 0},
        .size = bytes,
    });
}

static void pipe_clear_texture_uploads(void) {
    P.upload_n = 0;
    P.stage_used = 0;
    stage_destroy_retired();
}

static void *pipe_create_texture(void *ud, int w, int h, const uint8_t *pixels,
                                 int wrap, int filter, int mipmaps,
                                 int dynamic, int format) {
    (void)ud;
    pipe_tex *t = calloc(1, sizeof(pipe_tex));
    if (!t) {
        return NULL;
    }
    int indexed = format == EFX_TEX_FORMAT_INDEXED8;
    int bpp = indexed ? 1 : 4;
    int levels = 1;
    const uint8_t *data_ptr = pixels;
    size_t data_size = pixels ? (size_t)w * (size_t)h * (size_t)bpp : 0;
    uint8_t *packed = NULL;
    if (!indexed && mipmaps && pixels && (w > 1 || h > 1)) {
        levels = mip_level_count(w, h);
        if (levels > PIPE_MAX_MIPMAPS) {
            levels = PIPE_MAX_MIPMAPS;
        }
        size_t total = mip_chain_size(w, h, levels);
        packed = malloc(total);
        if (packed) {
            build_mip_chain(w, h, levels, pixels, packed);
            data_ptr = packed;
            data_size = total;
        } else {
            levels = 1; /* OOM: degrade to the base level */
        }
    }
    sg_image_usage usage;
    memset(&usage, 0, sizeof(usage));
    if (dynamic) {
        usage.copy_dst = true;
    }
    t->img = sg_make_image(&(sg_image_desc){
        .width = w,
        .height = h,
        .num_mipmaps = levels,
        .pixel_format = indexed ? SG_PIXELFORMAT_R8 : SG_PIXELFORMAT_RGBA8,
        .usage = usage,
        .data = {.ptr = data_ptr, .size = data_size},
    });
    free(packed);
    t->view = sg_make_view(&(sg_view_desc){
        .texture.image = t->img,
    });
    t->w = w;
    t->h = h;
    t->format = indexed ? EFX_TEX_FORMAT_INDEXED8 : EFX_TEX_FORMAT_RGBA8;
    t->wrap = wrap;
    t->filter = filter;
    t->mipmaps = levels > 1 ? 1 : 0;
    return t;
}

/* dynamic textures replace one mip-0 region: stage the region bytes in a
 * transient staging buffer, then copy them into the persistent image at the
 * frame's upload flush (outside passes, before playback). Contiguous rows
 * take one transient write; narrower source crops write one padded row at a
 * time so every staging write offset stays 4-byte aligned. */
static void pipe_update_texture(void *ud, void *native,
                                const efx_texture_update_region *region,
                                const uint8_t *pixels, int format) {
    (void)ud;
    pipe_tex *t = (pipe_tex *)native;
    if (!t || !pixels || !region || region->w <= 0 || region->h <= 0 ||
        region->src_w <= 0 || region->src_h <= 0) {
        return;
    }
    int bpp = format == EFX_TEX_FORMAT_INDEXED8 ? 1 : 4;
    int row_bytes = region->w * bpp;
    int contiguous = region->src_x == 0 && region->src_w == region->w;
    int row_pitch = contiguous ? row_bytes : ((row_bytes + 3) & ~3);
    size_t chunk_bytes = (size_t)row_pitch * (size_t)region->h;
    if (chunk_bytes == 0) {
        return;
    }
    if (P.upload_n >= P.upload_cap) {
        int ncap = P.upload_cap ? P.upload_cap * 2 : 32;
        pipe_tex_upload *grown =
            realloc(P.uploads, (size_t)ncap * sizeof(*grown));
        if (!grown) {
            return;
        }
        P.uploads = grown;
        P.upload_cap = ncap;
    }
    size_t off = (P.stage_used + 3u) & ~(size_t)3u;
    size_t need = off + chunk_bytes;
    if (P.stage_buf.id == SG_INVALID_ID || need > P.stage_size) {
        size_t nsize = P.stage_size ? P.stage_size : 64u * 1024u;
        while (nsize < chunk_bytes) {
            nsize *= 2;
        }
        sg_buffer nb = sg_make_buffer(&(sg_buffer_desc){
            .size = nsize,
            .usage = {.staging_buffer = true,
                      .write_transient = true,
                      .copy_src = true},
        });
        if (nb.id == SG_INVALID_ID) {
            return;
        }
        if (P.stage_buf.id != SG_INVALID_ID &&
            !stage_retire_add(P.stage_buf)) {
            sg_destroy_buffer(nb);
            return;
        }
        P.stage_buf = nb;
        P.stage_size = nsize;
        P.stage_used = 0;
        off = 0;
    }
    if (contiguous) {
        const uint8_t *src =
            pixels + ((size_t)region->src_y * (size_t)region->src_w +
                      (size_t)region->src_x) * (size_t)bpp;
        sg_write_buffer_transient(&(sg_write_buffer_desc){
            .src.data = {.ptr = src, .size = chunk_bytes},
            .dst = {.buffer = P.stage_buf, .offset = off},
            .size = chunk_bytes,
        });
    } else {
        for (int row = 0; row < region->h; row++) {
            const uint8_t *src =
                pixels + ((size_t)(region->src_y + row) *
                              (size_t)region->src_w +
                          (size_t)region->src_x) * (size_t)bpp;
            sg_write_buffer_transient(&(sg_write_buffer_desc){
                .src.data = {.ptr = src, .size = (size_t)row_bytes},
                .dst = {.buffer = P.stage_buf,
                        .offset = off + (size_t)row * (size_t)row_pitch},
                .size = (size_t)row_bytes,
            });
        }
    }
    P.stage_used = off + chunk_bytes;
    P.uploads[P.upload_n++] = (pipe_tex_upload){
        .image = t->img,
        .buffer = P.stage_buf,
        .offset = off,
        .x = region->x,
        .y = region->y,
        .w = region->w,
        .h = region->h,
        .row_pitch = row_pitch,
    };
}

/* issue all staged texture copies outside passes, then release any retired
 * staging buffers and reset the arena for the next frame */
static void pipe_flush_texture_uploads(void) {
    for (int i = 0; i < P.upload_n; i++) {
        const pipe_tex_upload *u = &P.uploads[i];
        int slice = u->row_pitch * u->h;
        sg_copy_buffer_to_image(&(sg_copy_buffer_to_image_desc){
            .src = {.buffer = u->buffer,
                    .offset = u->offset,
                    .bytes_per_row = u->row_pitch,
                    .bytes_per_slice = slice},
            .dst = {.image = u->image,
                    .mip_level = 0,
                    .x = u->x,
                    .y = u->y,
                    .slice = 0},
            .size = {.width = u->w, .height = u->h, .num_slices = 1},
        });
    }
    P.upload_n = 0;
    P.stage_used = 0;
    stage_destroy_retired();
}

static void pipe_destroy_texture(void *ud, void *native) {
    (void)ud;
    pipe_tex *t = (pipe_tex *)native;
    if (t) {
        sg_destroy_view(t->view);
        sg_destroy_image(t->img);
        free(t);
    }
}

/* F5a: color image omits pixel_format/sample_count on purpose — sokol
 * defaults them from the environment (ADR 0025's env-default rule); the
 * depth image needs the environment's depth format explicitly */
static void *pipe_create_render_target(void *ud, int w, int h) {
    (void)ud;
    pipe_rt *t = calloc(1, sizeof(pipe_rt));
    if (!t) {
        return NULL;
    }
    t->w = w;
    t->h = h;
    sg_environment env = sglue_environment();
    t->color = sg_make_image(&(sg_image_desc){
        .width = w,
        .height = h,
        .usage = {.color_attachment = true},
    });
    t->depth = sg_make_image(&(sg_image_desc){
        .width = w,
        .height = h,
        .pixel_format = env.defaults.depth_format,
        .usage = {.depth_stencil_attachment = true},
    });
    if (t->color.id == SG_INVALID_ID || t->depth.id == SG_INVALID_ID) {
        if (t->color.id != SG_INVALID_ID) {
            sg_destroy_image(t->color);
        }
        if (t->depth.id != SG_INVALID_ID) {
            sg_destroy_image(t->depth);
        }
        free(t);
        return NULL;
    }
    t->color_att = sg_make_view(&(sg_view_desc){
        .color_attachment.image = t->color,
    });
    t->depth_att = sg_make_view(&(sg_view_desc){
        .depth_stencil_attachment.image = t->depth,
    });
    t->color_tex = sg_make_view(&(sg_view_desc){
        .texture.image = t->color,
    });
    return t;
}

static void pipe_destroy_render_target(void *ud, void *native) {
    (void)ud;
    pipe_rt *t = (pipe_rt *)native;
    if (t) {
        sg_destroy_view(t->color_att);
        sg_destroy_view(t->depth_att);
        sg_destroy_view(t->color_tex);
        sg_destroy_image(t->color);
        sg_destroy_image(t->depth);
        free(t);
    }
}

static void *pipe_create_mesh(void *ud, const efx_mesh_gpu_surface *surfs,
                              int count) {
    (void)ud;
    if (count < 1) {
        return NULL;
    }
    pipe_mesh *m = calloc(1, sizeof(pipe_mesh));
    if (!m) {
        return NULL;
    }
    m->surface_count = count;
    m->surfaces = calloc((size_t)count, sizeof(pipe_mesh_surface));
    if (!m->surfaces) {
        free(m);
        return NULL;
    }
    for (int i = 0; i < count; i++) {
        pipe_mesh_surface *d = &m->surfaces[i];
        d->vertex_count = surfs[i].vertex_count;
        d->index_count = surfs[i].index_count;
        d->vbuf = sg_make_buffer(&(sg_buffer_desc){
            .data = {.ptr = surfs[i].interleaved,
                     .size = (size_t)surfs[i].vertex_count *
                             sizeof(pipe_mesh_vertex)},
        });
        if (surfs[i].skinned) {
            /* F7: second buffer for CPU-posed vertices (same layout/size) */
            d->posed_vbuf = sg_make_buffer(&(sg_buffer_desc){
                .size = (size_t)surfs[i].vertex_count *
                        sizeof(pipe_mesh_vertex),
                .usage = {.vertex_buffer = true, .write_transient = true},
            });
            d->has_posed = 1;
        }
        if (surfs[i].indices) {
            d->ibuf = sg_make_buffer(&(sg_buffer_desc){
                .usage = {.index_buffer = true},
                .data = {.ptr = surfs[i].indices,
                         .size = (size_t)surfs[i].index_count *
                                 sizeof(uint32_t)},
            });
        }
    }
    return m;
}

static void pipe_destroy_mesh(void *ud, void *native) {
    (void)ud;
    pipe_mesh *m = (pipe_mesh *)native;
    if (m) {
        for (int i = 0; i < m->surface_count; i++) {
            sg_destroy_buffer(m->surfaces[i].vbuf);
            sg_destroy_buffer(m->surfaces[i].ibuf);
            if (m->surfaces[i].has_posed) {
                sg_destroy_buffer(m->surfaces[i].posed_vbuf);
            }
        }
        free(m->surfaces);
        free(m);
    }
}

static uint32_t pack_color(const float c[4]) {
    uint32_t r = (uint32_t)(c[0] * 255.0f + 0.5f);
    uint32_t g = (uint32_t)(c[1] * 255.0f + 0.5f);
    uint32_t b = (uint32_t)(c[2] * 255.0f + 0.5f);
    uint32_t a = (uint32_t)(c[3] * 255.0f + 0.5f);
    return (a << 24) | (b << 16) | (g << 8) | r;
}

static pipe_vertex emit_vert(const efx_quad_record *r, int i, int flip_y) {
    /* corner i in strip order: TL, TR, BL, BR; local space is 0..w, 0..h */
    static const float lu[4] = {0, 1, 0, 1};
    static const float lv[4] = {0, 0, 1, 1};
    static const float su[4] = {0, 1, 0, 1};
    static const float sv[4] = {0, 0, 1, 1};
    pipe_vertex v;
    const uint32_t packed = pack_color(r->color);
    {
        float fx = r->m.a * lu[i] * r->w + r->m.c * lv[i] * r->h + r->m.tx;
        float fy = r->m.b * lu[i] * r->w + r->m.d * lv[i] * r->h + r->m.ty;
        v.x = 2.0f * fx / r->frame_w - 1.0f;
        v.y = 1.0f - 2.0f * fy / r->frame_h;
        /* GL-family backends land offscreen render output top-at-v=1,
           while sokol's image convention (and every upload) is top-at-v=0
           (ADR 0028: origin conventions are engine-owned). Rendering INTO
           a render target is flipped here so sampled content is upright
           on every backend; the default framebuffer is unaffected. */
        if (flip_y) {
            v.y = -v.y;
        }
        v.z = 0.0f; /* 2D quads ignore depth (pipeline compare ALWAYS) */
        v.u = (r->sx + su[i] * r->sw) / r->tw;
        v.v = (r->sy + sv[i] * r->sh) / r->th;
        v.r = (uint8_t)(packed & 0xff);
        v.g = (uint8_t)((packed >> 8) & 0xff);
        v.b = (uint8_t)((packed >> 16) & 0xff);
        v.a = (uint8_t)((packed >> 24) & 0xff);
    }
    return v;
}

/* append one quad in strip order; `bridge` continues the previous quad's
 * strip: duplicate its last vertex, then this quad's first vertex twice
 * (two degenerate triangles) */
static pipe_vertex *emit_quad(pipe_vertex *v, const efx_quad_record *r,
                              int flip_y, int bridge) {
    if (bridge) {
        v[0] = v[-1];
        v[1] = emit_vert(r, 0, flip_y);
        v += 2;
    }
    for (int i = 0; i < 4; i++) {
        *v++ = emit_vert(r, i, flip_y);
    }
    return v;
}

/* one frame-space shape vertex -> 2D strip vertex (white texture, color) */
static pipe_vertex emit_shape_vert(const efx_triangles_record *r,
                                   const efx_shape_vertex *s, int flip_y) {
    pipe_vertex v;
    v.x = 2.0f * s->x / r->frame_w - 1.0f;
    v.y = 1.0f - 2.0f * s->y / r->frame_h;
    if (flip_y) {
        v.y = -v.y;
    }
    v.z = 0.0f;
    v.u = 0.0f;
    v.v = 0.0f;
    v.r = (uint8_t)(s->rgba & 0xff);
    v.g = (uint8_t)((s->rgba >> 8) & 0xff);
    v.b = (uint8_t)((s->rgba >> 16) & 0xff);
    v.a = (uint8_t)((s->rgba >> 24) & 0xff);
    return v;
}

/* append each triangle of a shape batch as an isolated strip primitive,
 * bridging with the same last/first duplicate pattern as consecutive quads */
static pipe_vertex *emit_triangles(pipe_vertex *v,
                                   const efx_triangles_record *r,
                                   const efx_shape_vertex *pool, int flip_y,
                                   int bridge) {
    int triangles = r->vertex_count / 3;
    for (int t = 0; t < triangles; t++) {
        const efx_shape_vertex *src = &pool[r->first_vertex + t * 3];
        if (bridge || t > 0) {
            v[0] = v[-1];
            v[1] = emit_shape_vert(r, &src[0], flip_y);
            v += 2;
        }
        for (int i = 0; i < 3; i++) {
            *v++ = emit_shape_vert(r, &src[i], flip_y);
        }
    }
    return v;
}


/* the render sink this module installs; shared by install and the in-place
 * swap rebind (ADR 0057) */
static const efx_render_sink PIPE_SINK = {
    NULL, pipe_create_texture, pipe_destroy_texture, pipe_update_texture,
    pipe_create_mesh, pipe_destroy_mesh, NULL,
    pipe_create_render_target, pipe_destroy_render_target,
};

void efx_pipeline_install(void) {
    if (P.installed) {
        return;
    }
    memset(&P, 0, sizeof(P));

    P.quad_shd = sg_make_shader(quad_shader_desc(sg_query_backend()));
    P.quad_idx_shd = sg_make_shader(quad_idx_shader_desc(sg_query_backend()));
    P.mesh_shd = sg_make_shader(mesh_shader_desc(sg_query_backend()));
    P.mesh_inst_shd = sg_make_shader(mesh_inst_shader_desc(sg_query_backend()));

    static const sg_blend_state blends[3] = {
        /* alpha: src*sa + dst*(1-sa) */
        {.enabled = true,
         .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
         .dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
         .src_factor_alpha = SG_BLENDFACTOR_SRC_ALPHA,
         .dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA},
        /* additive: dst + src*sa */
        {.enabled = true,
         .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
         .dst_factor_rgb = SG_BLENDFACTOR_ONE,
         .src_factor_alpha = SG_BLENDFACTOR_SRC_ALPHA,
         .dst_factor_alpha = SG_BLENDFACTOR_ONE},
        /* subtractive: dst - src*sa */
        {.enabled = true,
         .op_rgb = SG_BLENDOP_SUBTRACT,
         .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
         .dst_factor_rgb = SG_BLENDFACTOR_ONE,
         .op_alpha = SG_BLENDOP_SUBTRACT,
         .src_factor_alpha = SG_BLENDFACTOR_SRC_ALPHA,
         .dst_factor_alpha = SG_BLENDFACTOR_ONE},
    };

    for (int i = 0; i < 3; i++) {
        sg_pipeline_desc qd = {
            .shader = P.quad_shd,
            .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
            .layout = {.buffers[0].stride = (int)sizeof(pipe_vertex),
                       .attrs = {[0] = {.format = SG_VERTEXFORMAT_FLOAT3},
                                 [1] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 12},
                                 [2] = {.format = SG_VERTEXFORMAT_UBYTE4N, .offset = 20}}},
            /* color format: environment default (matches the swapchain
               and the capture attachments on every backend) */
            .colors[0] = {.blend = blends[i]},
            .depth = {.compare = SG_COMPAREFUNC_ALWAYS, .write_enabled = false},
            .cull_mode = SG_CULLMODE_NONE,
            .sample_count = 1,
        };
        P.quad_pip[i] = sg_make_pipeline(&qd);
        /* F11 billboard/oriented-quad pipeline: the same shader and vertex
           layout, but depth-tested against opaque geometry with no depth
           write, so particles and sprites are occluded without occluding
           one another (ADR 0039) */
        qd.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
        P.bill_pip[i] = sg_make_pipeline(&qd);
        /* indexed-texture variants of the same quad/billboard pipeline:
           same vertex layout and blend state, palette lookup fragment stage */
        sg_pipeline_desc iqd = qd;
        iqd.shader = P.quad_idx_shd;
        iqd.depth.compare = SG_COMPAREFUNC_ALWAYS;
        P.quad_idx_pip[i] = sg_make_pipeline(&iqd);
        iqd.depth.compare = SG_COMPAREFUNC_LESS_EQUAL;
        P.bill_idx_pip[i] = sg_make_pipeline(&iqd);
        /* mesh pipelines: indexed triangles, depth-tested and writing
           backface culling on CCW front faces */
        sg_pipeline_desc md = {
            .shader = P.mesh_shd,
            .primitive_type = SG_PRIMITIVETYPE_TRIANGLES,
            /* mesh surfaces always draw indexed; non-indexed surfaces get
               a synthesized identity index buffer at upload (render.c) */
            .index_type = SG_INDEXTYPE_UINT32,
            /* all five attribute slots are declared so the layout matches
               the shader input signature on every backend (D3D11
               CreateInputLayout rejects partial coverage) */
            .layout = {.buffers[0].stride = (int)sizeof(pipe_mesh_vertex),
                       .attrs = {[ATTR_mesh_a_pos] = {.format = SG_VERTEXFORMAT_FLOAT3, .offset = 0},
                                 [ATTR_mesh_a_normal] = {.format = SG_VERTEXFORMAT_FLOAT3, .offset = 12},
                                 [ATTR_mesh_a_uv] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 24},
                                 [ATTR_mesh_a_uv1] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 32},
                                 [ATTR_mesh_a_color] = {.format = SG_VERTEXFORMAT_FLOAT4, .offset = 40}}},
            .colors[0] = {.blend = blends[i]},
            .depth = {.compare = SG_COMPAREFUNC_LESS_EQUAL,
                      .write_enabled = true},
            .cull_mode = SG_CULLMODE_BACK,
            .face_winding = SG_FACEWINDING_CCW,
            .sample_count = 1,
        };
        for (int w = 0; w < 2; w++) {
            /* w=1 depth write on (default), w=0 depth test only (sky/decals) */
            md.depth.write_enabled = w ? true : false;
            md.face_winding = SG_FACEWINDING_CCW;
            P.mesh_pip[i][w] = sg_make_pipeline(&md);
            md.face_winding = SG_FACEWINDING_CW;
            P.mesh_pip_cw[i][w] = sg_make_pipeline(&md);
        }

        /* the same surface state with the instanced vertex stage: the mesh
           vertex stays on buffer 0; the per-copy MVP/model/tint stream is
           buffer 1 with a per-instance step rate. 14 attributes total. */
        sg_pipeline_desc mid = md;
        mid.shader = P.mesh_inst_shd;
        mid.layout.buffers[1].stride = (int)sizeof(pipe_mesh_instance);
        mid.layout.buffers[1].step_func = SG_VERTEXSTEP_PER_INSTANCE;
        mid.layout.buffers[1].step_rate = 1;
        mid.layout.attrs[ATTR_mesh_inst_a_inst_mvp0] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 0};
        mid.layout.attrs[ATTR_mesh_inst_a_inst_mvp1] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 16};
        mid.layout.attrs[ATTR_mesh_inst_a_inst_mvp2] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 32};
        mid.layout.attrs[ATTR_mesh_inst_a_inst_mvp3] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 48};
        mid.layout.attrs[ATTR_mesh_inst_a_inst_model0] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 64};
        mid.layout.attrs[ATTR_mesh_inst_a_inst_model1] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 80};
        mid.layout.attrs[ATTR_mesh_inst_a_inst_model2] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 96};
        mid.layout.attrs[ATTR_mesh_inst_a_inst_model3] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 112};
        mid.layout.attrs[ATTR_mesh_inst_a_inst_tint] =
            (sg_vertex_attr_state){.buffer_index = 1,
                                   .format = SG_VERTEXFORMAT_FLOAT4,
                                   .offset = 128};
        for (int w = 0; w < 2; w++) {
            mid.depth.write_enabled = w ? true : false;
            mid.face_winding = SG_FACEWINDING_CCW;
            P.mesh_inst_pip[i][w] = sg_make_pipeline(&mid);
            mid.face_winding = SG_FACEWINDING_CW;
            P.mesh_inst_pip_cw[i][w] = sg_make_pipeline(&mid);
        }
    }

    /* directional shadow pass: depth-only pipeline (no color attachments),
       comparison sampler with NEAREST filtering (D32F is not filterable on
       WebGL2; the fragment shader does the PCF taps), and a 1x1 depth view
       bound when the frame has no shadow map. */
    P.shadow_shd = sg_make_shader(shadow_shader_desc(sg_query_backend()));
    P.shadow_smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_NEAREST,
        .mag_filter = SG_FILTER_NEAREST,
        .mipmap_filter = SG_FILTER_NEAREST,
        .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
        .wrap_v = SG_WRAP_CLAMP_TO_EDGE,
        .compare = SG_COMPAREFUNC_LESS_EQUAL,
    });
    P.shadow_img = (sg_image){0};
    P.shadow_att = (sg_view){0};
    P.shadow_tex = (sg_view){0};
    P.shadow_dummy_img = sg_make_image(&(sg_image_desc){
        .width = 1,
        .height = 1,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
        .usage = {.depth_stencil_attachment = true},
    });
    P.shadow_dummy_tex = sg_make_view(&(sg_view_desc){
        .texture.image = P.shadow_dummy_img,
    });
    P.shadow_dummy_att = sg_make_view(&(sg_view_desc){
        .depth_stencil_attachment.image = P.shadow_dummy_img,
    });
    /* the shadow shader always samples slot 5; give the 1x1 fallback depth
       image defined content (clear + store) so the validation layer accepts
       sampling it before any real shadow map exists */
    if (P.shadow_dummy_att.id != SG_INVALID_ID) {
        sg_pass_action pa;
        memset(&pa, 0, sizeof(pa));
        pa.depth.load_action = SG_LOADACTION_CLEAR;
        pa.depth.store_action = SG_STOREACTION_STORE;
        pa.depth.clear_value = 1.0f;
        sg_begin_pass(&(sg_pass){
            .action = pa,
            .attachments = {.depth_stencil = P.shadow_dummy_att},
        });
        sg_end_pass();
    }
    P.shadow_pip = sg_make_pipeline(&(sg_pipeline_desc){
        .shader = P.shadow_shd,
        .primitive_type = SG_PRIMITIVETYPE_TRIANGLES,
        .index_type = SG_INDEXTYPE_UINT32,
        .layout = {.buffers[0].stride = (int)sizeof(pipe_mesh_vertex),
                   .attrs = {[ATTR_shadow_a_pos] = {.format = SG_VERTEXFORMAT_FLOAT3, .offset = 0},
                             [ATTR_shadow_a_uv] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 24}}},
        .colors[0] = {.pixel_format = SG_PIXELFORMAT_NONE},
        .depth = {.pixel_format = SG_PIXELFORMAT_DEPTH,
                  .compare = SG_COMPAREFUNC_LESS_EQUAL,
                  .write_enabled = true},
        /* two-sided: a single-sided or posed quad can face away from the
           light while still needing to cast; the receiver normal/depth bias
           handles the extra near/far depth pair on closed meshes */
        .cull_mode = SG_CULLMODE_NONE,
        .sample_count = 1,
    });

    /* D3D11/Metal use a 0..1 depth range: fold the GL-style (-1..1)
       projection into clip space at playback (ADR 0025) */
    P.depth_remap = sg_query_features().origin_top_left ? 1 : 0;
    /* GL-family backends land offscreen render output top-at-v=1 (ADR
       0028): rendering INTO a render target flips y engine-side */
    P.rt_flip = P.depth_remap ? 0 : 1;

    P.smp = sg_make_sampler(&(sg_sampler_desc){.min_filter = SG_FILTER_LINEAR,
                                               .mag_filter = SG_FILTER_LINEAR});
    P.smp_nearest = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_NEAREST, .mag_filter = SG_FILTER_NEAREST});
    P.vbuf_size = 256 * 1024;
    P.vbuf = sg_make_buffer(&(sg_buffer_desc){
        .size = P.vbuf_size,
        .usage = {.vertex_buffer = true, .write_transient = true},
    });
    P.inst_vbuf_size = 64 * 1024;
    P.inst_vbuf = sg_make_buffer(&(sg_buffer_desc){
        .size = P.inst_vbuf_size,
        .usage = {.vertex_buffer = true, .write_transient = true},
    });

    /* F5b post passes: a static fullscreen quad (triangle strip, top-left
       uv origin) and one uniform-driven pipeline per pass type */
    static const post_vertex post_quad[4] = {
        {-1.0f, 1.0f, 0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 0.0f},
        {-1.0f, -1.0f, 0.0f, 1.0f},
        {1.0f, -1.0f, 1.0f, 1.0f},
    };
    P.post_vbuf = sg_make_buffer(&(sg_buffer_desc){
        .data = {.ptr = post_quad, .size = sizeof(post_quad)},
    });
    P.post_shd[POST_COLOR] = sg_make_shader(post_color_shader_desc(sg_query_backend()));
    P.post_shd[POST_BLUR] = sg_make_shader(post_blur_shader_desc(sg_query_backend()));
    P.post_shd[POST_BRIGHT] = sg_make_shader(post_bright_shader_desc(sg_query_backend()));
    P.post_shd[POST_MIX] = sg_make_shader(post_mix_shader_desc(sg_query_backend()));
    P.post_shd[POST_COMPOSITE] = sg_make_shader(post_composite_shader_desc(sg_query_backend()));
    P.post_shd[POST_COPY] = sg_make_shader(post_copy_shader_desc(sg_query_backend()));
    P.post_shd[POST_DOWNSAMPLE] = sg_make_shader(post_downsample_shader_desc(sg_query_backend()));
    for (int i = 0; i < POST_PROG_COUNT; i++) {
        P.post_pip[i] = sg_make_pipeline(&(sg_pipeline_desc){
            .shader = P.post_shd[i],
            .primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP,
            .layout = {.buffers[0].stride = (int)sizeof(post_vertex),
                       .attrs = {[0] = {.format = SG_VERTEXFORMAT_FLOAT2},
                                 [1] = {.format = SG_VERTEXFORMAT_FLOAT2, .offset = 8}}},
            .depth = {.compare = SG_COMPAREFUNC_ALWAYS, .write_enabled = false},
            .cull_mode = SG_CULLMODE_NONE,
            .sample_count = 1,
        });
    }
    P.installed = 1;

    efx_render_install_sink(&PIPE_SINK);
    uint64_t white = efx_render_white_texture(); /* engine-owned 1x1 white (D5) */
    pipe_tex *wt = (pipe_tex *)efx_render_texture_native(white);
    P.white_view = wt ? wt->view : (sg_view){0}; /* absent F4b maps fall back */
    efx_render_palette_sync(); /* hidden palette atlas starts as the default ramp */
}

/* Rebind after efx_render_reset (ADR 0057): the sg context and pipelines are
 * still alive, but the render reset freed the engine white texture and left
 * R.sink cleared. Re-install the sink and re-derive the white view so absent
 * material maps keep sampling white. */
void efx_pipeline_rebind(void) {
    if (!P.installed) {
        efx_pipeline_install();
        return;
    }
    /* resources from the old game are gone: drop pending texture copies
       before the reset palette schedules any new upload */
    pipe_clear_texture_uploads();
    if (P.stage_buf.id != SG_INVALID_ID) {
        sg_destroy_buffer(P.stage_buf);
        P.stage_buf = (sg_buffer){0};
        P.stage_size = 0;
    }
    efx_render_install_sink(&PIPE_SINK);
    uint64_t white = efx_render_white_texture();
    pipe_tex *wt = (pipe_tex *)efx_render_texture_native(white);
    P.white_view = wt ? wt->view : (sg_view){0};
    efx_render_palette_sync(); /* recreate/re-upload the hidden palette atlas */
    P.shadow_valid = 0; /* the next frame regenerates the map if enabled */
}

/* 3D camera + mesh playback (F3): per record, compose MVP from the
 * recorded camera and draw every surface in surface order (design
 * D3/D4/D7); equal-depth fragments resolve by record order because the
 * playback order is the record order */
static const float *view_projection(const efx_camera3d *cam, float aspect,
                                    int flip) {
    if (P.pv_valid && P.pv_aspect == aspect && P.pv_flip == flip &&
        memcmp(&P.pv_cam, cam, sizeof(*cam)) == 0) {
        return P.pv;
    }
    float up[3] = {0, 1, 0};
    float view[16], proj[16];
    efx_math_look_at(view, cam->pos, cam->target, up);
    efx_math_perspective(proj, cam->fov, aspect, cam->near_z, cam->far_z);
    efx_math_mul(P.pv, proj, view);
    if (flip) {
        /* GL-family RT passes: flip y so the attachment lands in sokol's
           top-at-v=0 image convention (F5a, ADR 0028); winding is
           compensated by the CW pipeline variants */
        for (int c = 0; c < 4; c++) {
            P.pv[c * 4 + 1] = -P.pv[c * 4 + 1];
        }
    }
    P.pv_cam = *cam;
    P.pv_aspect = aspect;
    P.pv_flip = flip;
    P.pv_valid = 1;
    return P.pv;
}

/* pass-action builder (moved from platform.c: playback owns its passes) */
static sg_pass_action pipe_pass_action(const float clear[4]) {
    sg_pass_action pa;
    memset(&pa, 0, sizeof(pa));
    pa.colors[0].load_action = SG_LOADACTION_CLEAR;
    pa.colors[0].clear_value = (sg_color){clear[0], clear[1], clear[2], clear[3]};
    /* F3 depth: cleared to far (1.0) each pass */
    pa.depth.load_action = SG_LOADACTION_CLEAR;
    pa.depth.clear_value = 1.0f;
    return pa;
}

/* the default segment renders into the swapchain, or into the capture
   attachments when the platform overrides them (Metal goldens) */
static void begin_default_pass(const float clear[4]) {
    if (P.default_atts.colors[0].id != SG_INVALID_ID) {
        sg_begin_pass(&(sg_pass){
            .action = pipe_pass_action(clear),
            .attachments = P.default_atts,
        });
    } else {
        /* sokol_app's acquire must happen once per frame; later default
           passes in the same frame reuse the acquired swapchain */
        if (!P.swapchain_valid) {
            P.swapchain = sglue_swapchain();
            P.swapchain_valid = 1;
        }
        sg_begin_pass(&(sg_pass){
            .action = pipe_pass_action(clear),
            .swapchain = P.swapchain,
        });
    }
}

void efx_pipeline_set_default_attachments(void *atts) {
    if (atts) {
        P.default_atts = *(sg_attachments *)atts;
    } else {
        memset(&P.default_atts, 0, sizeof(P.default_atts));
    }
}

/* texture coercion (ADR 0028): a sampling handle resolves through the
 * texture registry first, then the render-target registry */
static sg_view view_for_handle(uint64_t h) {
    pipe_tex *t = (pipe_tex *)efx_render_texture_native(h);
    if (t) {
        return t->view;
    }
    pipe_rt *rt = (pipe_rt *)efx_render_target_native(h);
    return rt ? rt->color_tex : (sg_view){0};
}

/* F6b/F6e: get-or-create the cached sampler for a (wrap, filter, mipmaps) set */
static sg_sampler tex_sampler(int wrap, int filter, int mipmaps) {
    if (wrap < 0 || wrap > 2) {
        wrap = EFX_TEX_WRAP_REPEAT;
    }
    if (filter != EFX_FILTER_NEAREST && filter != EFX_FILTER_LINEAR) {
        filter = EFX_FILTER_LINEAR;
    }
    mipmaps = mipmaps ? 1 : 0;
    if (P.tex_smp[wrap][filter][mipmaps].id == SG_INVALID_ID) {
        sg_filter f = filter == EFX_FILTER_NEAREST ? SG_FILTER_NEAREST
                                                   : SG_FILTER_LINEAR;
        sg_wrap w = wrap == EFX_TEX_WRAP_CLAMP
                        ? SG_WRAP_CLAMP_TO_EDGE
                        : wrap == EFX_TEX_WRAP_MIRROR ? SG_WRAP_MIRRORED_REPEAT
                                                      : SG_WRAP_REPEAT;
        P.tex_smp[wrap][filter][mipmaps] = sg_make_sampler(&(sg_sampler_desc){
            .min_filter = f,
            .mag_filter = f,
            .mipmap_filter = mipmaps ? f : SG_FILTER_NEAREST,
            .wrap_u = w,
            .wrap_v = w,
        });
    }
    return P.tex_smp[wrap][filter][mipmaps];
}

/* per-sample sampler: a texture's own sampler, or the default for absent
 * maps / render targets / non-texture handles */
static sg_sampler sampler_for_handle(uint64_t h) {
    pipe_tex *t = (pipe_tex *)efx_render_texture_native(h);
    return t ? tex_sampler(t->wrap, t->filter, t->mipmaps) : P.smp;
}

/* per-record uniform preparation shared by the opaque sweep and the
 * transparent replay; returns the live mesh (NULL = destroyed/gone) */
static pipe_mesh *mesh_record_setup(const efx_mesh_record *mr, float aspect,
                                    int flip, vs_params_t *vs,
                                    fs_params_t *fs, sg_view *white_view) {
    pipe_mesh *m = (pipe_mesh *)efx_render_mesh_native(mr->mesh);
    if (!m) {
        return NULL;
    }
    float mvp[16];
    efx_math_mul(mvp, view_projection(&mr->camera, aspect, flip), mr->transform);
    if (P.depth_remap) {
        /* row 2 of the clip matrix: z' = 0.5*z_clip + 0.5*w_clip maps the
           GL-style (-1..1) range onto the D3D11/Metal (0..1) range;
           monotonic, so depth comparisons and ties are unchanged. Row 3
           carries the perspective w in every column (not just the
           translation), so the fold must cover all four columns
           (ADR 0025). */
        for (int c = 0; c < 4; c++) {
            mvp[c * 4 + 2] = 0.5f * mvp[c * 4 + 2] + 0.5f * mvp[c * 4 + 3];
        }
    }

    memset(vs, 0, sizeof(*vs));
    memcpy(vs->mvp, mvp, sizeof(mvp));
    memcpy(vs->model, mr->transform, sizeof(vs->model));
    efx_math_normal_matrix(vs->normal_mat, mr->transform);
    if (P.shadow_valid) {
        memcpy(vs->shadow_matrix, P.shadow_fit.lookup,
               sizeof(vs->shadow_matrix));
        vs->shadow_vs[0] = P.shadow_fit.normal_bias;
    } else {
        efx_math_identity(vs->shadow_matrix);
    }

    memset(fs, 0, sizeof(*fs));
    fs->tint[0] = mr->color[0];
    fs->tint[1] = mr->color[1];
    fs->tint[2] = mr->color[2];
    fs->tint[3] = mr->color[3];
    fs->camera_pos[0] = mr->camera.pos[0];
    fs->camera_pos[1] = mr->camera.pos[1];
    fs->camera_pos[2] = mr->camera.pos[2];
    for (int i = 0; i < EFX_MAX_POINT_LIGHTS; i++) {
        const efx_point_light *p = &mr->lights.points[i];
        if (!p->enabled) {
            continue;
        }
        fs->point_pos[i][0] = p->pos[0];
        fs->point_pos[i][1] = p->pos[1];
        fs->point_pos[i][2] = p->pos[2];
        fs->point_pos[i][3] = p->range;
        fs->point_color[i][0] = p->color[0];
        fs->point_color[i][1] = p->color[1];
        fs->point_color[i][2] = p->color[2];
        fs->point_color[i][3] = 1.0f;
    }
    if (mr->lights.directional.enabled) {
        fs->dir_dir[0] = mr->lights.directional.dir[0];
        fs->dir_dir[1] = mr->lights.directional.dir[1];
        fs->dir_dir[2] = mr->lights.directional.dir[2];
        fs->dir_dir[3] = 1.0f;
        fs->dir_color[0] = mr->lights.directional.color[0];
        fs->dir_color[1] = mr->lights.directional.color[1];
        fs->dir_color[2] = mr->lights.directional.color[2];
    }
    if (mr->fog.enabled) {
        /* fog (lit path only): rgb + enabled flag in a; mode/density/near/far
           match the shader's fog_params packing */
        fs->fog_color[0] = mr->fog.color[0];
        fs->fog_color[1] = mr->fog.color[1];
        fs->fog_color[2] = mr->fog.color[2];
        fs->fog_color[3] = 1.0f;
        fs->fog_params[0] = (float)mr->fog.mode;
        fs->fog_params[1] = mr->fog.density;
        fs->fog_params[2] = mr->fog.near_z;
        fs->fog_params[3] = mr->fog.far_z;
    }
    fs->shadow_params[0] = P.shadow_valid ? 1.0f : 0.0f;
    fs->shadow_params[1] = P.shadow_valid ? P.shadow_fit.depth_bias : 0.0f;
    fs->shadow_params[2] = 1.0f / (float)EFX_SHADOW_MAP_SIZE;

    uint64_t white = efx_render_white_texture(); /* absent-map fallback (D3) */
    pipe_tex *white_tex = (pipe_tex *)efx_render_texture_native(white);
    *white_view = white_tex ? white_tex->view : P.white_view;
    return m;
}

/* fill the per-surface material fragment uniforms and map handles; shared by
 * the per-record path and the instanced run path */
static void mesh_surface_material(const efx_mesh_record *mr, int i,
                                  fs_params_t *fs, uint64_t maps[5]) {
    efx_material mat;
    efx_render_mesh_surface_material(mr->mesh, i, &mat);
    /* scene ambient is the surface default; an explicitly supplied material
       ambient color replaces it for this surface (record snapshot wins) */
    memcpy(fs->ambient,
           mat.has_ambient_color ? mat.ambient : mr->lights.ambient,
           sizeof(fs->ambient));
    memcpy(fs->diffuse, mat.diffuse, sizeof(fs->diffuse));
    memcpy(fs->specular, mat.specular, sizeof(fs->specular));
    memcpy(fs->emissive, mat.emissive, sizeof(fs->emissive));
    fs->mat_params[0] = mat.shininess;
    fs->mat_params[1] = mat.unlit ? 1.0f : 0.0f;
    fs->mat_params[2] = (float)mat.alpha_mode;
    fs->ambient_map_params[0] = mat.ambient_map_strength;
    fs->ambient_map_params[1] = (float)mat.ambient_map_uv;
    fs->ambient_map_params[2] = (float)mat.ambient_map_channel;
    fs->ambient_map_params[3] = 0.0f;
    fs->toon_params[0] = mat.toon_threshold;
    fs->toon_params[1] = mat.toon_softness;
    fs->toon_params[2] = mat.toon_enabled ? 1.0f : 0.0f;
    fs->toon_params[3] = 0.0f;
    maps[0] = mat.ambient_map;
    maps[1] = mat.diffuse_map;
    maps[2] = mat.specular_map;
    maps[3] = mat.emissive_map;
    maps[4] = mat.alpha_mask;
}

/* write-transient buffers do not survive into the next frame: upload the
 * CPU-posed vertex array once per frame (and on pose revision changes)
 * before the surface is first bound in that frame */
static int ensure_posed_vertex_buffer(const efx_mesh_record *mr, int surface,
                                      pipe_mesh_surface *s) {
    if (!(mr->skinned && s->has_posed)) {
        return 0;
    }
    uint32_t rev = efx_render_mesh_pose_revision(mr->mesh);
    if (s->posed_frame != P.frame_seq || s->posed_rev != rev) {
        const float *p = efx_render_mesh_posed(mr->mesh, surface);
        if (!p) {
            return 0;
        }
        pipe_write_transient(s->posed_vbuf, p,
                             (size_t)s->vertex_count *
                                 sizeof(pipe_mesh_vertex));
        s->posed_rev = rev;
        s->posed_frame = P.frame_seq;
    }
    return 1;
}

/* draw one mesh surface; `depth_write` selects the pipeline row (0 = test
   only — the transparent replay forces this regardless of the record's
   option) and `*cur_key` carries the applied-pipeline cache across the
   surfaces of one record */
static void mesh_record_surface(const efx_mesh_record *mr, pipe_mesh *m, int i,
                                vs_params_t *vs, fs_params_t *fs,
                                sg_view white_view, int flip, int depth_write,
                                int *cur_key) {
    pipe_mesh_surface *s = &m->surfaces[i];
    /* D4: per-surface blend resolved at record time; switch the
       pipeline only when the blend or depth-write variant changes and
       re-apply the vs uniforms the pipeline change invalidates
       (documented order: pipeline -> bindings -> uniforms -> draw) */
    int blend = mr->surface_blend[i];
    int key = blend * 2 + depth_write;
    if (key != *cur_key) {
        sg_apply_pipeline(flip ? P.mesh_pip_cw[blend][depth_write]
                               : P.mesh_pip[blend][depth_write]);
        sg_apply_uniforms(UB_vs_params,
                          &(sg_range){.ptr = vs, .size = sizeof(*vs)});
        *cur_key = key;
    }
    uint64_t maps[5];
    mesh_surface_material(mr, i, fs, maps);
    /* F4b D3: bind all five maps; absent ones fall back to the engine
       white texture (color maps sample (1,1,1,1); the mask samples
       alpha 1, so it never discards). One shared sampler for all. */
    sg_bindings bnd = {0};
    /* F7: draw the CPU-posed buffer instead of the bind-pose buffer */
    if (ensure_posed_vertex_buffer(mr, i, s)) {
        bnd.vertex_buffers[0] = s->posed_vbuf;
    } else {
        bnd.vertex_buffers[0] = s->vbuf;
    }
    bnd.index_buffer = s->ibuf;
    for (int k = 0; k < 5; k++) {
        sg_view map_view = view_for_handle(maps[k]);
        bnd.views[k] = map_view.id != SG_INVALID_ID ? map_view : white_view;
        bnd.samplers[k] = sampler_for_handle(maps[k]);
    }
    /* shadow map slot: the real depth view, or the 1x1 dummy while shadows
       are off/no map exists; the comparison sampler is always valid */
    bnd.views[5] = P.shadow_valid ? P.shadow_tex : P.shadow_dummy_tex;
    bnd.samplers[5] = P.shadow_smp;
    sg_apply_bindings(&bnd);
    /* documented order: pipeline -> bindings -> uniforms -> draw */
    sg_apply_uniforms(UB_fs_params,
                      &(sg_range){.ptr = fs, .size = sizeof(*fs)});
    sg_draw(0, s->index_count, 1);
}

/* view-space z of the record origin: the sort key for the transparent
 * pass. Pre-projection, so the D3D11/Metal depth fold (monotonic) cannot
 * reorder it; ascending z = far first for a GL-convention camera. */
static float trans_sort_z(const efx_mesh_record *mr) {
    float view[16];
    float up[3] = {0, 1, 0};
    efx_math_look_at(view, mr->camera.pos, mr->camera.target, up);
    const float *t = mr->transform;
    return view[2] * t[12] + view[6] * t[13] + view[10] * t[14] + view[14];
}

static int trans_cmp(const void *a, const void *b) {
    const pipe_trans_entry *x = (const pipe_trans_entry *)a;
    const pipe_trans_entry *y = (const pipe_trans_entry *)b;
    if (x->z < y->z) {
        return -1;
    }
    if (x->z > y->z) {
        return 1;
    }
    if (x->rec != y->rec) {
        return x->rec < y->rec ? -1 : 1;
    }
    return x->surface < y->surface ? -1 : (x->surface > y->surface ? 1 : 0);
}

static void reset_view(int w, int h);
static int apply_viewport3d(const efx_viewport3d *vp, int pass_w, int pass_h,
                            int flip);

/* sort the deferred blend surfaces back-to-front and replay them; the
   [blend][0] pipeline row is forced (test-only, never writes depth) */
static void flush_transparent(const efx_record *records, int pass_w,
                              int pass_h) {
    if (P.trans_n == 0) {
        return;
    }
    qsort(P.trans, (size_t)P.trans_n, sizeof(pipe_trans_entry), trans_cmp);
    vs_params_t vs;
    fs_params_t fs;
    sg_view white_view;
    int cur_rec = -1;
    int cur_key = -1;
    int flip = 0;
    pipe_mesh *m = NULL;
    const efx_mesh_record *mr = NULL;
    for (int e = 0; e < P.trans_n; e++) {
        const pipe_trans_entry *t = &P.trans[e];
        if (t->rec != cur_rec) {
            if (mr) {
                reset_view(pass_w, pass_h);
            }
            cur_rec = t->rec;
            flip = t->flip;
            mr = &records[t->rec].u.mesh;
            if (!apply_viewport3d(&mr->viewport, pass_w, pass_h, flip)) {
                m = NULL;
                cur_key = -1;
                continue;
            }
            m = mesh_record_setup(mr, mr->viewport.aspect, flip, &vs, &fs,
                                  &white_view);
            cur_key = -1;
            if (!m) {
                reset_view(pass_w, pass_h);
                continue;
            }
        }
        if (!m) {
            continue;
        }
        mesh_record_surface(mr, m, t->surface, &vs, &fs, white_view, flip, 0,
                            &cur_key);
    }
    if (mr) {
        reset_view(pass_w, pass_h);
    }
    P.trans_n = 0;
}

/* defer one blend-mode surface to the transparent side list */
static void trans_push(int rec_index, int surface, const efx_mesh_record *mr,
                       int flip) {
    if (P.trans_n >= P.trans_cap) {
        int next = P.trans_cap > 0 ? P.trans_cap * 2 : 64;
        pipe_trans_entry *grown =
            (pipe_trans_entry *)realloc(P.trans, (size_t)next *
                                                     sizeof(pipe_trans_entry));
        if (!grown) {
            return; /* OOM: the surface is dropped this frame, as on budget */
        }
        P.trans = grown;
        P.trans_cap = next;
    }
    pipe_trans_entry *t = &P.trans[P.trans_n++];
    t->rec = rec_index;
    t->surface = surface;
    t->z = trans_sort_z(mr);
    t->flip = flip;
}

static void play_mesh_record(const efx_mesh_record *mr, float aspect, int flip,
                             int rec_index) {
    vs_params_t vs;
    fs_params_t fs;
    sg_view white_view;
    pipe_mesh *m = mesh_record_setup(mr, aspect, flip, &vs, &fs, &white_view);
    if (!m) {
        return;
    }
    int cur_key = -1;
    int depth_write = mr->depth_write ? 1 : 0;
    for (int i = 0; i < m->surface_count; i++) {
        pipe_mesh_surface *s = &m->surfaces[i];
        if (!s->index_count) {
            continue;
        }
        /* material-alpha-modes: blend surfaces defer to the pass's sorted
           transparent sub-pass (route snapshotted at record time); the
           record index keys the deferred entry for the replay */
        if (mr->surface_alpha[i] == EFX_ALPHA_BLEND) {
            trans_push(rec_index, i, mr, flip);
            continue;
        }
        mesh_record_surface(mr, m, i, &vs, &fs, white_view, flip, depth_write,
                            &cur_key);
    }
}

/* playback of a coalesced mesh run: one instanced draw per opaque/mask
 * surface; blend surfaces are deferred per record so the existing sort is
 * untouched. All records share the mesh and the fragment-side state, so the
 * material/binding setup happens once per surface. */
static void play_mesh_run(const efx_record *records, int start, int count,
                          float aspect, int flip, int inst_first) {
    const efx_mesh_record *mr = &records[start].u.mesh;
    vs_params_t vs;
    fs_params_t fs;
    sg_view white_view;
    pipe_mesh *m = mesh_record_setup(mr, aspect, flip, &vs, &fs, &white_view);
    if (!m) {
        return;
    }
    vs_inst_params_t vi;
    memset(&vi, 0, sizeof(vi));
    memcpy(vi.shadow_matrix, vs.shadow_matrix, sizeof(vi.shadow_matrix));
    memcpy(vi.shadow_vs, vs.shadow_vs, sizeof(vi.shadow_vs));

    for (int k = 0; k < count; k++) {
        const efx_mesh_record *rr = &records[start + k].u.mesh;
        for (int i = 0; i < m->surface_count; i++) {
            if (rr->surface_alpha[i] == EFX_ALPHA_BLEND) {
                trans_push(start + k, i, rr, flip);
            }
        }
    }

    /* per-copy tint arrives through the flat varying; the draw-level tint
       uniform is neutral for the instanced program */
    fs.tint[0] = fs.tint[1] = fs.tint[2] = fs.tint[3] = 1.0f;
    int depth_write = mr->depth_write ? 1 : 0;
    int cur_key = -1;
    for (int i = 0; i < m->surface_count; i++) {
        pipe_mesh_surface *s = &m->surfaces[i];
        if (!s->index_count) {
            continue;
        }
        if (mr->surface_alpha[i] == EFX_ALPHA_BLEND) {
            continue; /* deferred per record above */
        }
        int blend = mr->surface_blend[i];
        int key = 64 + blend * 2 + depth_write;
        if (key != cur_key) {
            sg_apply_pipeline(flip ? P.mesh_inst_pip_cw[blend][depth_write]
                                   : P.mesh_inst_pip[blend][depth_write]);
            sg_apply_uniforms(UB_vs_inst_params,
                              &(sg_range){.ptr = &vi, .size = sizeof(vi)});
            cur_key = key;
        }
        uint64_t maps[5];
        mesh_surface_material(mr, i, &fs, maps);

        sg_bindings bnd = {0};
        if (ensure_posed_vertex_buffer(mr, i, s)) {
            bnd.vertex_buffers[0] = s->posed_vbuf;
        } else {
            bnd.vertex_buffers[0] = s->vbuf;
        }
        bnd.vertex_buffers[1] = P.inst_vbuf;
        bnd.vertex_buffer_offsets[1] =
            inst_first * (int)sizeof(pipe_mesh_instance);
        bnd.index_buffer = s->ibuf;
        for (int k = 0; k < 5; k++) {
            sg_view map_view = view_for_handle(maps[k]);
            bnd.views[k] =
                map_view.id != SG_INVALID_ID ? map_view : white_view;
            bnd.samplers[k] = sampler_for_handle(maps[k]);
        }
        bnd.views[5] = P.shadow_valid ? P.shadow_tex : P.shadow_dummy_tex;
        bnd.samplers[5] = P.shadow_smp;
        sg_apply_bindings(&bnd);
        sg_apply_uniforms(UB_fs_params,
                          &(sg_range){.ptr = &fs, .size = sizeof(fs)});
        sg_draw(0, s->index_count, count);
    }
}

/* ------------------------------------------------- directional shadows */

/* allocate the fixed shadow map lazily on the first frame that needs it */
static int shadow_ensure_map(void) {
    if (P.shadow_img.id != SG_INVALID_ID) {
        return 1;
    }
    P.shadow_img = sg_make_image(&(sg_image_desc){
        .width = EFX_SHADOW_MAP_SIZE,
        .height = EFX_SHADOW_MAP_SIZE,
        .pixel_format = SG_PIXELFORMAT_DEPTH,
        .usage = {.depth_stencil_attachment = true},
    });
    if (P.shadow_img.id == SG_INVALID_ID) {
        return 0;
    }
    P.shadow_att = sg_make_view(&(sg_view_desc){
        .depth_stencil_attachment.image = P.shadow_img,
    });
    P.shadow_tex = sg_make_view(&(sg_view_desc){
        .texture.image = P.shadow_img,
    });
    if (P.shadow_att.id == SG_INVALID_ID || P.shadow_tex.id == SG_INVALID_ID) {
        if (P.shadow_att.id != SG_INVALID_ID) sg_destroy_view(P.shadow_att);
        if (P.shadow_tex.id != SG_INVALID_ID) sg_destroy_view(P.shadow_tex);
        sg_destroy_image(P.shadow_img);
        P.shadow_img = (sg_image){0};
        P.shadow_att = (sg_view){0};
        P.shadow_tex = (sg_view){0};
        return 0;
    }
    return 1;
}

static int shadow_grow_casters(void) {
    int next = P.caster_cap > 0 ? P.caster_cap * 2 : 64;
    efx_shadow_bounds *grown =
        realloc(P.casters, (size_t)next * sizeof(*P.casters));
    if (!grown) {
        return 0;
    }
    P.casters = grown;
    P.caster_cap = next;
    return 1;
}

static int mesh_record_has_caster(const efx_mesh_record *mr, pipe_mesh *m) {
    for (int i = 0; i < m->surface_count && i < EFX_MESH_MAX_SURFACES; i++) {
        if (mr->surface_alpha[i] != EFX_ALPHA_BLEND &&
            m->surfaces[i].index_count > 0) {
            return 1;
        }
    }
    return 0;
}

/* Gather world-space caster bounds for the light-space z range. Only records
 * that can actually write shadow depth contribute; x/y still comes from the
 * canonical camera frustum. */
static void shadow_collect_casters(const efx_record *records, int count) {
    P.caster_count = 0;
    for (int i = 0; i < count; i++) {
        const efx_record *r = &records[i];
        if (r->type != EFX_RECORD_MESH) {
            continue;
        }
        const efx_mesh_record *mr = &r->u.mesh;
        if (!mr->depth_write) {
            continue;
        }
        pipe_mesh *m = (pipe_mesh *)efx_render_mesh_native(mr->mesh);
        if (!m || !mesh_record_has_caster(mr, m)) {
            continue;
        }
        float bmin[3], bmax[3];
        if (!efx_render_mesh_bounds(mr->mesh, bmin, bmax)) {
            continue;
        }
        if (P.caster_count >= P.caster_cap && !shadow_grow_casters()) {
            return; /* OOM: the fit falls back to the frustum-only range */
        }
        efx_shadow_bounds *b = &P.casters[P.caster_count];
        if (efx_shadow_world_bounds(mr->transform, bmin, bmax, b->min,
                                    b->max)) {
            P.caster_count++;
        }
    }
}

/* Render the frame's single directional shadow map. Called before the scene
 * pass opens; leaves P.shadow_valid = 0 when disabled or nothing can cast. */
static void shadow_play(const efx_record *records, int count) {
    P.shadow_valid = 0;
    if (!efx_render_shadows() || count <= 0) {
        return;
    }

    const efx_mesh_record *canon = NULL;
    for (int i = 0; i < count; i++) {
        if (records[i].type == EFX_RECORD_MESH &&
            records[i].u.mesh.lights.directional.enabled) {
            canon = &records[i].u.mesh;
            break;
        }
    }
    if (!canon) {
        return; /* no directional light in the recorded scene */
    }

    shadow_collect_casters(records, count);
    if (P.caster_count == 0) {
        return; /* nothing casts, so the receiver stays unshadowed */
    }

    float aspect = canon->viewport.aspect > 0.0f
                       ? canon->viewport.aspect
                       : 4.0f / 3.0f;
    efx_shadow_fit fit;
    if (!efx_shadow_fit_camera(&canon->camera, aspect,
                               canon->lights.directional.dir, P.casters,
                               P.caster_count, EFX_SHADOW_DISTANCE,
                               EFX_SHADOW_MAP_SIZE, P.depth_remap, P.rt_flip,
                               &fit)) {
        return;
    }
    P.shadow_fit = fit;
    if (!shadow_ensure_map()) {
        return;
    }

    sg_pass_action pa;
    memset(&pa, 0, sizeof(pa));
    pa.depth.load_action = SG_LOADACTION_CLEAR;
    /* Metal defaults an attachment to DontCare, which leaves the sampled map
       undefined after the pass; explicitly store the cleared/written depth. */
    pa.depth.store_action = SG_STOREACTION_STORE;
    pa.depth.clear_value = 1.0f;
    sg_begin_pass(&(sg_pass){
        .action = pa,
        .attachments = {.depth_stencil = P.shadow_att},
    });
    sg_apply_pipeline(P.shadow_pip);

    for (int i = 0; i < count; i++) {
        const efx_record *r = &records[i];
        if (r->type != EFX_RECORD_MESH) {
            continue;
        }
        const efx_mesh_record *mr = &r->u.mesh;
        if (!mr->depth_write) {
            continue;
        }
        pipe_mesh *m = (pipe_mesh *)efx_render_mesh_native(mr->mesh);
        if (!m) {
            continue;
        }
        for (int s = 0; s < m->surface_count; s++) {
            pipe_mesh_surface *surf = &m->surfaces[s];
            if (surf->index_count <= 0 ||
                mr->surface_alpha[s] == EFX_ALPHA_BLEND) {
                continue;
            }
            efx_material mat;
            efx_render_mesh_surface_material(mr->mesh, s, &mat);

            sg_bindings bnd = {0};
            if (ensure_posed_vertex_buffer(mr, s, surf)) {
                bnd.vertex_buffers[0] = surf->posed_vbuf;
            } else {
                bnd.vertex_buffers[0] = surf->vbuf;
            }
            bnd.index_buffer = surf->ibuf;

            int has_mask = 0;
            sg_view mask_view = P.white_view;
            sg_sampler mask_smp = P.smp;
            if (mat.alpha_mask) {
                sg_view mv = view_for_handle(mat.alpha_mask);
                if (mv.id != SG_INVALID_ID) {
                    has_mask = 1;
                    mask_view = mv;
                    mask_smp = sampler_for_handle(mat.alpha_mask);
                }
            }
            bnd.views[0] = mask_view;
            bnd.samplers[0] = mask_smp;
            sg_apply_bindings(&bnd);

            shadow_fs_params_t fs;
            memset(&fs, 0, sizeof(fs));
            fs.shadow_params[0] = has_mask ? 1.0f : 0.0f;
            sg_apply_uniforms(UB_shadow_fs_params,
                              &(sg_range){.ptr = &fs, .size = sizeof(fs)});

            shadow_vs_params_t vs;
            efx_math_mul(vs.light_mvp, P.shadow_fit.raster, mr->transform);
            sg_apply_uniforms(UB_shadow_vs_params,
                              &(sg_range){.ptr = &vs, .size = sizeof(vs)});

            sg_draw(0, surf->index_count, 1);
        }
    }
    sg_end_pass();
    P.shadow_valid = 1;
}

/* ------------------------------------------------- F5b post passes */

/* scene dimension at the current render scale (rounded up) */
static int post_dim(int surface, float scale) {
    if (surface <= 0) {
        return 1;
    }
    int v = (int)ceilf((float)surface * scale);
    return v < 1 ? 1 : v;
}

/* begin a pass on a target handle (0 = the default surface/capture) */
static void post_begin_pass(uint64_t dst, const float clear[4]) {
    if (!dst) {
        begin_default_pass(clear);
        return;
    }
    pipe_rt *rt = (pipe_rt *)efx_render_target_native(dst);
    if (!rt) {
        begin_default_pass(clear);
        return;
    }
    sg_begin_pass(&(sg_pass){
        .action = pipe_pass_action(clear),
        .attachments = {.colors[0] = rt->color_att,
                        .depth_stencil = rt->depth_att},
    });
}

/* one fullscreen post pass: bind up to two sources (one sampler), apply the
 * pass's fragment uniforms when `fs` is given, draw, end. y-flip follows the
 * destination surface. */
static void post_draw(int prog, uint64_t dst, uint64_t tex_a, uint64_t tex_b,
                      sg_sampler smp, const void *fs, size_t fs_size) {
    static const float clear[4] = {0, 0, 0, 0};
    post_begin_pass(dst, clear);
    sg_apply_pipeline(P.post_pip[prog]);
    post_vs_params_t vs;
    memset(&vs, 0, sizeof(vs));
    vs.post_params[0] = dst && P.rt_flip ? -1.0f : 1.0f;
    sg_apply_uniforms(UB_post_vs_params, &(sg_range){.ptr = &vs, .size = sizeof(vs)});
    sg_bindings bnd = {0};
    bnd.vertex_buffers[0] = P.post_vbuf;
    bnd.views[0] = view_for_handle(tex_a);
    bnd.samplers[0] = smp;
    if (tex_b) {
        bnd.views[1] = view_for_handle(tex_b);
        bnd.samplers[1] = smp;
    }
    sg_apply_bindings(&bnd);
    if (fs) {
        sg_apply_uniforms(1, &(sg_range){.ptr = fs, .size = fs_size});
    }
    sg_draw(0, 4, 1);
    sg_end_pass();
}

/* separable blur: horizontal `src` -> `t0`, then vertical `t0` -> `t1` */
static void blur_two_pass(uint64_t src, uint64_t t0, uint64_t t1, float dx,
                          float dy) {
    post_blur_params_t bu;
    memset(&bu, 0, sizeof(bu));
    bu.blur_dir[0] = dx;
    post_draw(POST_BLUR, t0, src, 0, P.smp, &bu, sizeof(bu));
    memset(&bu, 0, sizeof(bu));
    bu.blur_dir[1] = dy;
    post_draw(POST_BLUR, t1, t0, 0, P.smp, &bu, sizeof(bu));
}

/* 2x box downsample into a half-res target (four bilinear taps); the
   bloom and large-radius blur use this instead of a single-tap copy */
static void downsample_half(uint64_t dst, uint64_t src, int src_w, int src_h) {
    post_downsample_params_t dp;
    memset(&dp, 0, sizeof(dp));
    dp.src_texel[0] = 1.0f / (float)src_w;
    dp.src_texel[1] = 1.0f / (float)src_h;
    post_draw(POST_DOWNSAMPLE, dst, src, 0, P.smp, &dp, sizeof(dp));
}

/* execute one chain entry: read `src` (src_w x src_h), write the mixed
 * result to `dst` (0 = default surface). The internal pass structure is
 * registry-owned and invisible to scripts. */
static void run_post_entry(const efx_post_entry *e, uint64_t src, int src_w,
                           int src_h, uint64_t dst) {
    switch (e->effect) {
    case EFX_POST_COLOR_FILTER: {
        post_color_params_t u;
        memset(&u, 0, sizeof(u));
        u.color_params[0] = e->u.color_filter.brightness;
        u.color_params[1] = e->u.color_filter.contrast;
        u.color_params[2] = e->u.color_filter.saturation;
        u.color_params[3] = e->mix;
        memcpy(u.tint, e->u.color_filter.tint, sizeof(u.tint));
        post_draw(POST_COLOR, dst, src, 0, P.smp, &u, sizeof(u));
        break;
    }
    case EFX_POST_BLUR: {
        float radius = e->u.blur.radius;
        post_mix_params_t mu;
        memset(&mu, 0, sizeof(mu));
        mu.mix_params[0] = e->mix;
        if (radius > 8.0f) {
            /* downsample chain: blur at half res, then upsample in the mix
               pass (bilinear sampling of the half-size result) */
            int hw = post_dim(src_w, 0.5f), hh = post_dim(src_h, 0.5f);
            uint64_t h0 = efx_render_post_half_target(0, hw, hh);
            uint64_t h1 = efx_render_post_half_target(1, hw, hh);
            if (!h0 || !h1) {
                break;
            }
            downsample_half(h0, src, src_w, src_h);
            blur_two_pass(h0, h1, h0, (radius * 0.5f) / (4.0f * (float)hw),
                          (radius * 0.5f) / (4.0f * (float)hh));
            post_draw(POST_MIX, dst, src, h0, P.smp, &mu, sizeof(mu));
        } else {
            uint64_t t0 = efx_render_post_temp_target(2, src_w, src_h);
            uint64_t t1 = efx_render_post_temp_target(3, src_w, src_h);
            if (!t0 || !t1) {
                break;
            }
            blur_two_pass(src, t0, t1, radius / (4.0f * (float)src_w),
                          radius / (4.0f * (float)src_h));
            post_draw(POST_MIX, dst, src, t1, P.smp, &mu, sizeof(mu));
        }
        break;
    }
    case EFX_POST_BLOOM: {
        /* downsample to half res, threshold there, blur, then composite
           with headroom at full res */
        int hw = post_dim(src_w, 0.5f), hh = post_dim(src_h, 0.5f);
        uint64_t h0 = efx_render_post_half_target(0, hw, hh);
        uint64_t h1 = efx_render_post_half_target(1, hw, hh);
        if (!h0 || !h1) {
            break;
        }
        downsample_half(h1, src, src_w, src_h);
        post_bright_params_t bp;
        memset(&bp, 0, sizeof(bp));
        bp.bright_params[0] = e->u.bloom.threshold;
        post_draw(POST_BRIGHT, h0, h1, 0, P.smp, &bp, sizeof(bp));
        /* keep the glow's screen fraction stable across resolutions: the
           480p step is the pre-change 2/half expression exactly */
        float s = 2.0f * fmaxf(1.0f, (float)src_h / 480.0f);
        blur_two_pass(h0, h1, h0, s / (float)hw, s / (float)hh);
        post_composite_params_t cp;
        memset(&cp, 0, sizeof(cp));
        cp.comp_params[0] = e->u.bloom.strength;
        cp.comp_params[1] = e->mix;
        post_draw(POST_COMPOSITE, dst, src, h0, P.smp, &cp, sizeof(cp));
        break;
    }
    default:
        break;
    }
}

/* the default target's resolve: run the chain in array order through
 * engine-owned temporaries, or blit the scene when only the render scale
 * changed. `scene` holds the rendered default segment. */
static void run_post_chain(uint64_t scene, int sw, int sh) {
    int count = 0;
    efx_post_entry entries[EFX_POST_MAX_ENTRIES];
    efx_render_post_effects(entries, &count);
    if (count == 0) {
        float scale = 1.0f;
        int filter = EFX_FILTER_LINEAR;
        efx_render_render_scale(&scale, &filter);
        sg_sampler smp = filter == EFX_FILTER_NEAREST ? P.smp_nearest : P.smp;
        post_draw(POST_COPY, 0, scene, 0, smp, NULL, 0);
        return;
    }
    uint64_t src = scene;
    for (int i = 0; i < count; i++) {
        int last = i == count - 1;
        uint64_t dst = last ? 0 : efx_render_post_temp_target(i & 1, sw, sh);
        run_post_entry(&entries[i], src, sw, sh, dst);
        if (!last) {
            src = dst;
        }
    }
}

/* ------------------------------------------------- F11 billboard playback */

/* grow the shared scratch to hold at least `need` vertices */
static int scratch_reserve(int need) {
    if (need <= P.scratch_cap) {
        return 1;
    }
    int cap = P.scratch_cap ? P.scratch_cap : 64;
    while (cap < need) {
        cap *= 2;
    }
    pipe_vertex *grown = realloc(P.scratch, (size_t)cap * sizeof(pipe_vertex));
    if (!grown) {
        return 0;
    }
    P.scratch = grown;
    P.scratch_cap = cap;
    return 1;
}

/* per-record aspect and RT flip (default surface = scene target when post
 * is active; a render-target record uses the target's extent) */
static float rec_aspect(const efx_record *r, int use_post, int scene_w,
                        int scene_h, int vw, int vh) {
    if (r->type == EFX_RECORD_MESH) {
        return r->u.mesh.viewport.aspect;
    }
    if (r->type == EFX_RECORD_BILLBOARD) {
        return r->u.billboard.viewport.aspect;
    }
    if (r->type == EFX_RECORD_PARTICLES) {
        return r->u.particles.viewport.aspect;
    }
    int w, h;
    if (r->target) {
        efx_render_target_size(r->target, &w, &h);
    } else {
        w = use_post ? scene_w : vw;
        h = use_post ? scene_h : vh;
    }
    return (w > 0 && h > 0) ? (float)w / (float)h : 4.0f / 3.0f;
}

static int rec_flip(const efx_record *r, int use_post) {
    return P.rt_flip && (use_post || r->target != 0);
}

static void bill_clip(const float mvp[16], const float w[3], float out[3]) {
    float x = w[0], y = w[1], z = w[2];
    float cx = mvp[0] * x + mvp[4] * y + mvp[8] * z + mvp[12];
    float cy = mvp[1] * x + mvp[5] * y + mvp[9] * z + mvp[13];
    float cz = mvp[2] * x + mvp[6] * y + mvp[10] * z + mvp[14];
    float cw = mvp[3] * x + mvp[7] * y + mvp[11] * z + mvp[15];
    if (cw != 0.0f) {
        out[0] = cx / cw;
        out[1] = cy / cw;
        out[2] = cz / cw;
    } else {
        out[0] = cx;
        out[1] = cy;
        out[2] = cz;
    }
    if (P.depth_remap) {
        out[2] = 0.5f * out[2] + 0.5f;
    }
}

/* quad corners in strip order TL,TR,BL,BR */
static const float BILL_LX[4] = {-0.5f, 0.5f, -0.5f, 0.5f};
static const float BILL_LY[4] = {0.5f, 0.5f, -0.5f, -0.5f};
static const float BILL_SU[4] = {0, 1, 0, 1};
static const float BILL_SV[4] = {0, 0, 1, 1};

/* build rotated in-plane axes for a facing mode */
static void bill_axes(const efx_camera3d *cam, int facing, const float normal[3],
                      float rotation, float rr[3], float uu[3]) {
    float right[3], up[3];
    efx_render_billboard_basis(cam, facing, normal, right, up);
    float a = rotation * (float)(M_PI / 180.0);
    float cs = cosf(a), sn = sinf(a);
    for (int k = 0; k < 3; k++) {
        rr[k] = right[k] * cs + up[k] * sn;
        uu[k] = -right[k] * sn + up[k] * cs;
    }
}

/* append one billboard in strip order; `bridge` continues the previous
 * billboard's strip: duplicate its last vertex, then this billboard's first
 * vertex twice (two degenerate triangles) — the emit_quad pattern */
static pipe_vertex *emit_billboard(pipe_vertex *v,
                                   const efx_billboard_record *b, float aspect,
                                   int flip, int bridge) {
    const float *vp = view_projection(&b->camera, aspect, flip);
    float mvp[16];
    memcpy(mvp, vp, sizeof(mvp));
    float rr[3], uu[3];
    bill_axes(&b->camera, b->facing, b->normal, b->rotation, rr, uu);
    uint32_t packed = pack_color(b->color);
    pipe_vertex q4[4];
    for (int i = 0; i < 4; i++) {
        float w[3];
        for (int k = 0; k < 3; k++) {
            w[k] = b->pos[k] + rr[k] * (BILL_LX[i] * b->w) +
                   uu[k] * (BILL_LY[i] * b->h);
        }
        float ndc[3];
        bill_clip(mvp, w, ndc);
        q4[i].x = ndc[0];
        q4[i].y = ndc[1];
        q4[i].z = ndc[2];
        q4[i].u = (b->sx + BILL_SU[i] * b->sw) / (b->tw > 0 ? b->tw : 1.0f);
        q4[i].v = (b->sy + BILL_SV[i] * b->sh) / (b->th > 0 ? b->th : 1.0f);
        q4[i].r = (uint8_t)(packed & 0xff);
        q4[i].g = (uint8_t)((packed >> 8) & 0xff);
        q4[i].b = (uint8_t)((packed >> 16) & 0xff);
        q4[i].a = (uint8_t)((packed >> 24) & 0xff);
    }
    if (bridge) {
        v[0] = v[-1];
        v[1] = q4[0];
        v += 2;
    }
    for (int i = 0; i < 4; i++) {
        *v++ = q4[i];
    }
    return v;
}

static void emit_particle_world(pipe_vertex out[4],
                                const efx_particle_view *p,
                                const efx_camera3d *cam, int facing,
                                const float normal[3], float aspect, int flip) {
    const float *vp = view_projection(cam, aspect, flip);
    float mvp[16];
    memcpy(mvp, vp, sizeof(mvp));
    float rr[3], uu[3];
    bill_axes(cam, facing, normal, p->angle, rr, uu);
    uint32_t packed = pack_color(p->color);
    float u0 = p->uv[0], v0 = p->uv[1], u1 = p->uv[2], v1 = p->uv[3];
    for (int i = 0; i < 4; i++) {
        float w[3];
        for (int k = 0; k < 3; k++) {
            w[k] = p->pos[k] + rr[k] * (BILL_LX[i] * p->size) +
                   uu[k] * (BILL_LY[i] * p->size);
        }
        float ndc[3];
        bill_clip(mvp, w, ndc);
        out[i].x = ndc[0];
        out[i].y = ndc[1];
        out[i].z = ndc[2];
        out[i].u = u0 + BILL_SU[i] * (u1 - u0);
        out[i].v = v0 + BILL_SV[i] * (v1 - v0);
        out[i].r = (uint8_t)(packed & 0xff);
        out[i].g = (uint8_t)((packed >> 8) & 0xff);
        out[i].b = (uint8_t)((packed >> 16) & 0xff);
        out[i].a = (uint8_t)((packed >> 24) & 0xff);
    }
}

static void emit_particle_screen(pipe_vertex out[4],
                                 const efx_particle_view *p,
                                 const efx_particle_record *pr, int flip) {
    efx_affine m = efx_camera_matrix(&pr->camera2d, pr->frame_w, pr->frame_h);
    uint32_t packed = pack_color(p->color);
    float u0 = p->uv[0], v0 = p->uv[1], u1 = p->uv[2], v1 = p->uv[3];
    for (int i = 0; i < 4; i++) {
        float cx = p->pos[0] + BILL_LX[i] * p->size;
        float cy = p->pos[1] + BILL_LY[i] * p->size;
        float fx = m.a * cx + m.c * cy + m.tx;
        float fy = m.b * cx + m.d * cy + m.ty;
        out[i].x = 2.0f * fx / (pr->frame_w > 0 ? pr->frame_w : 1.0f) - 1.0f;
        out[i].y = 1.0f - 2.0f * fy / (pr->frame_h > 0 ? pr->frame_h : 1.0f);
        if (flip) {
            out[i].y = -out[i].y;
        }
        out[i].z = 0.0f;
        out[i].u = u0 + BILL_SU[i] * (u1 - u0);
        out[i].v = v0 + BILL_SV[i] * (v1 - v0);
        out[i].r = (uint8_t)(packed & 0xff);
        out[i].g = (uint8_t)((packed >> 8) & 0xff);
        out[i].b = (uint8_t)((packed >> 16) & 0xff);
        out[i].a = (uint8_t)((packed >> 24) & 0xff);
    }
}

/* append a quad to a triangle strip, inserting degenerate triangles after
 * the first so consecutive particle quads are not bridged by a visible
 * triangle (the same trick the 2D quad run uses) */
static pipe_vertex *append_strip_quad(pipe_vertex *v, const pipe_vertex q[4],
                                      int first) {
    if (!first) {
        v[0] = v[-1];
        v[1] = q[0];
        v[2] = q[0];
        v += 3;
    }
    memcpy(v, q, sizeof(pipe_vertex) * 4);
    return v + 4;
}

/* world-space particle views sorted back-to-front (alpha batches only) */
typedef struct {
    const efx_particle_view *view;
    float depth;
} particle_sort;

static int particle_cmp(const void *a, const void *b) {
    const particle_sort *pa = a, *pb = b;
    if (pa->depth < pb->depth) return 1; /* farther first */
    if (pa->depth > pb->depth) return -1;
    return 0;
}

/* grow the shared scratch to hold at least `needed` strip vertices */
static int ensure_scratch(int needed) {
    if (needed <= 0) {
        return 1;
    }
    int cap = needed + 4;
    if (cap > P.scratch_cap) {
        pipe_vertex *grown = realloc(P.scratch, (size_t)cap * sizeof(pipe_vertex));
        if (!grown) {
            return 0;
        }
        P.scratch = grown;
        P.scratch_cap = cap;
    }
    return 1;
}

/* grow a pair of parallel int arrays to hold at least `need` entries; the
 * call site's OOM branch is unchanged (both reallocs must succeed) */
static int grow_int_pair(int **a, int **b, int *cap, int need) {
    if (need <= *cap) {
        return 1;
    }
    int ncap = *cap ? *cap : 64;
    while (ncap < need) {
        ncap *= 2;
    }
    int *na = realloc(*a, (size_t)ncap * sizeof(int));
    int *nb = realloc(*b, (size_t)ncap * sizeof(int));
    if (na) *a = na;
    if (nb) *b = nb;
    if (!na || !nb) {
        return 0;
    }
    *cap = ncap;
    return 1;
}

/* emit every 2D run (quads and shape triangle batches) into the scratch,
 * recording each run's first vertex and vertex count; returns the total
 * vertex count */
static int emit_2d_runs(const efx_record *records, const efx_draw_run *runs,
                        int run_count, const efx_shape_vertex *shape_verts,
                        int *run_first, int *run_verts, int use_post) {
    pipe_vertex *v = P.scratch;
    for (int ri = 0; ri < run_count; ri++) {
        run_first[ri] = (int)(v - P.scratch);
        int start = (int)(v - P.scratch);
        for (int q = 0; q < runs[ri].count; q++) {
            const efx_record *r = &records[runs[ri].start + q];
            int flip = P.rt_flip && (use_post || r->target != 0);
            if (r->type == EFX_RECORD_QUAD) {
                v = emit_quad(v, &r->u.quad, flip, q > 0);
            } else {
                v = emit_triangles(v, &r->u.triangles, shape_verts, flip,
                                   q > 0);
            }
        }
        run_verts[ri] = (int)(v - P.scratch) - start;
    }
    return (int)(v - P.scratch);
}

/* order world-space particle views back-to-front for an alpha batch */
static particle_sort *sort_particles_back_to_front(
    const efx_particle_record *pr, const efx_particle_view *views, int pc) {
    particle_sort *order = malloc((size_t)pc * sizeof(particle_sort));
    if (!order) {
        return NULL;
    }
    const float *cp = pr->camera.pos;
    float fwd[3] = {pr->camera.target[0] - cp[0],
                    pr->camera.target[1] - cp[1],
                    pr->camera.target[2] - cp[2]};
    float fl = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
    if (fl > 0.0f) {
        fwd[0] /= fl; fwd[1] /= fl; fwd[2] /= fl;
    }
    for (int k = 0; k < pc; k++) {
        order[k].view = &views[k];
        order[k].depth =
            (views[k].pos[0] - cp[0]) * fwd[0] +
            (views[k].pos[1] - cp[1]) * fwd[1] +
            (views[k].pos[2] - cp[2]) * fwd[2];
    }
    qsort(order, (size_t)pc, sizeof(particle_sort), particle_cmp);
    return order;
}

/* F11: emit billboard and particle vertices after the quad batch (same
 * vertex format; drawn with the depth-tested billboard pipeline). Billboard
 * records are emitted run-aware (playback-quick-wins D3): the first record
 * of each run writes 4 vertices, each later record continues the strip with
 * a 2-vertex bridge; `boff/bcnt` stay particles-only. Returns the total
 * vertex count, or -1 on allocation failure */
static int emit_billboards_and_particles(const efx_record *records, int count,
                                         const efx_billboard_run *bruns,
                                         int brun_count, int *brun_first,
                                         int *brun_verts, int *boff, int *bcnt,
                                         int use_post, int scene_w, int scene_h,
                                         int vw, int vh, int total) {
    int ri = 0;
    for (int i = 0; i < count; i++) {
        const efx_record *r = &records[i];
        if (r->type == EFX_RECORD_BILLBOARD) {
            while (ri < brun_count && bruns[ri].start + bruns[ri].count <= i) {
                ri++;
            }
            int first = ri < brun_count && bruns[ri].start == i;
            if (first) {
                /* reserve the whole run: 4 verts + a 2-vert bridge each
                   for every later record in the run */
                int need = 4 + (bruns[ri].count - 1) * 6;
                if (!scratch_reserve(total + need)) return -1;
                brun_first[ri] = total;
            }
            pipe_vertex *v = P.scratch + total;
            v = emit_billboard(v, &r->u.billboard,
                              rec_aspect(r, use_post, scene_w, scene_h, vw, vh),
                              rec_flip(r, use_post), !first);
            total = (int)(v - P.scratch);
            brun_verts[ri] = total - brun_first[ri];
        } else if (r->type == EFX_RECORD_PARTICLES) {
            uint64_t sys = r->u.particles.system;
            int pc = 0;
            const efx_particle_view *views =
                efx_render_particles_views(sys, &pc);
            int space = efx_render_particles_space(sys);
            if (pc <= 0 || !views) {
                continue;
            }
            /* reserve 4 verts per quad plus 3 bridge verts between them */
            int need = pc * 4 + (pc - 1) * 3;
            if (!scratch_reserve(total + need)) return -1;
            pipe_vertex *v = P.scratch + total;
            int start = total;
            int blend = r->u.particles.blend;
            pipe_vertex q4[4];
            if (space == EFX_SPACE_WORLD) {
                int facing = efx_render_particles_facing(sys);
                float normal[3];
                efx_render_particles_normal(sys, normal);
                float aspect = rec_aspect(r, use_post, scene_w, scene_h, vw, vh);
                int flip = rec_flip(r, use_post);
                if (blend == EFX_BLEND_ALPHA && pc > 1) {
                    particle_sort *order =
                        sort_particles_back_to_front(&r->u.particles, views, pc);
                    if (!order) return -1;
                    for (int k = 0; k < pc; k++) {
                        emit_particle_world(q4, order[k].view,
                                            &r->u.particles.camera, facing,
                                            normal, aspect, flip);
                        v = append_strip_quad(v, q4, k == 0);
                    }
                    free(order);
                } else {
                    for (int k = 0; k < pc; k++) {
                        emit_particle_world(q4, &views[k],
                                            &r->u.particles.camera, facing,
                                            normal, aspect, flip);
                        v = append_strip_quad(v, q4, k == 0);
                    }
                }
            } else {
                int flip = rec_flip(r, use_post);
                for (int k = 0; k < pc; k++) {
                    emit_particle_screen(q4, &views[k], &r->u.particles, flip);
                    v = append_strip_quad(v, q4, k == 0);
                }
            }
            boff[i] = start;
            bcnt[i] = need;
            total += need;
        }
    }
    return total;
}

/* upload the emitted vertices into the shared dynamic vertex buffer */
static void upload_vertices(int vcount) {
    if (vcount <= 0) {
        return;
    }
    size_t bytes = (size_t)vcount * sizeof(pipe_vertex);
    if (bytes > P.vbuf_size) {
        /* sokol buffers are fixed-size: replace with a larger one
           (updated once per frame, so a fresh buffer is safe here) */
        size_t size = P.vbuf_size;
        while (size < bytes) {
            size *= 2;
        }
        sg_destroy_buffer(P.vbuf);
        P.vbuf = sg_make_buffer(&(sg_buffer_desc){
            .size = size,
            .usage = {.vertex_buffer = true, .write_transient = true},
        });
        P.vbuf_size = size;
    }
    pipe_write_transient(P.vbuf, P.scratch, bytes);
}

/* grow one int array to hold at least `need` entries */
static int grow_int_array(int **a, int *cap, int need) {
    if (need <= *cap) {
        return 1;
    }
    int ncap = *cap ? *cap : 64;
    while (ncap < need) {
        ncap *= 2;
    }
    int *na = realloc(*a, (size_t)ncap * sizeof(int));
    if (!na) {
        return 0;
    }
    *a = na;
    *cap = ncap;
    return 1;
}

/* upload the frame's per-instance data; fixed-size Sokol buffers are
 * replaced when the run set grows past the current allocation */
static void upload_instances(int count) {
    if (count <= 0) {
        return;
    }
    size_t bytes = (size_t)count * sizeof(pipe_mesh_instance);
    if (bytes > P.inst_vbuf_size) {
        size_t size = P.inst_vbuf_size;
        while (size < bytes) {
            size *= 2;
        }
        sg_destroy_buffer(P.inst_vbuf);
        P.inst_vbuf = sg_make_buffer(&(sg_buffer_desc){
            .size = size,
            .usage = {.vertex_buffer = true, .write_transient = true},
        });
        P.inst_vbuf_size = size;
    }
    pipe_write_transient(P.inst_vbuf, P.inst_scratch, bytes);
}

/* pre-emit all mesh-run instances once per frame, mirroring the quad batch:
 * CPU-compose each record's MVP with the run's shared view-projection, then
 * upload the contiguous instance stream before the first pass. */
static int prepare_mesh_instances(const efx_record *records,
                                  const efx_mesh_run *runs, int run_count,
                                  int use_post, int scene_w, int scene_h,
                                  int vw, int vh) {
    if (run_count <= 0) {
        return 1;
    }
    int total = 0;
    for (int i = 0; i < run_count; i++) {
        total += runs[i].count;
    }
    if (total <= 0) {
        return 1;
    }
    if (total > P.inst_scratch_cap) {
        int cap = P.inst_scratch_cap ? P.inst_scratch_cap : 64;
        while (cap < total) {
            cap *= 2;
        }
        pipe_mesh_instance *grown = realloc(
            P.inst_scratch, (size_t)cap * sizeof(pipe_mesh_instance));
        if (!grown) {
            return 0;
        }
        P.inst_scratch = grown;
        P.inst_scratch_cap = cap;
    }
    if (!grow_int_array(&P.mesh_run_first, &P.mesh_run_cap, run_count)) {
        return 0;
    }
    int at = 0;
    for (int i = 0; i < run_count; i++) {
        const efx_record *first = &records[runs[i].start];
        const efx_mesh_record *fm = &first->u.mesh;
        float aspect = rec_aspect(first, use_post, scene_w, scene_h, vw, vh);
        int flip = rec_flip(first, use_post);
        const float *vp = view_projection(&fm->camera, aspect, flip);
        P.mesh_run_first[i] = at;
        for (int j = 0; j < runs[i].count; j++) {
            const efx_mesh_record *mr = &records[runs[i].start + j].u.mesh;
            pipe_mesh_instance *inst = &P.inst_scratch[at++];
            efx_math_mul(inst->mvp, vp, mr->transform);
            if (P.depth_remap) {
                /* same ADR 0025 fold as mesh_record_setup: map the GL-style
                   clip depth onto D3D11/Metal's 0..1 range */
                for (int c = 0; c < 4; c++) {
                    inst->mvp[c * 4 + 2] =
                        0.5f * inst->mvp[c * 4 + 2] +
                        0.5f * inst->mvp[c * 4 + 3];
                }
            }
            memcpy(inst->model, mr->transform, sizeof(inst->model));
            memcpy(inst->tint, mr->color, sizeof(inst->tint));
        }
    }
    upload_instances(total);
    return 1;
}

/* apply the 2D texture pipeline for a run, bind the shared vertex buffer +
 * texture view/sampler (plus the palette atlas for indexed textures) and
 * draw a vertex range (skipped when the texture is not live) */
static void draw_textured(int depth_test, int blend, uint64_t handle,
                          int first, int count, int palette) {
    int indexed = efx_render_texture_format(handle) == EFX_TEX_FORMAT_INDEXED8;
    sg_pipeline pip;
    if (indexed) {
        pip = depth_test ? P.bill_idx_pip[blend] : P.quad_idx_pip[blend];
    } else {
        pip = depth_test ? P.bill_pip[blend] : P.quad_pip[blend];
    }
    sg_apply_pipeline(pip);
    sg_bindings bnd = {0};
    bnd.vertex_buffers[0] = P.vbuf;
    sg_view view = view_for_handle(handle);
    if (view.id != SG_INVALID_ID) {
        bnd.views[0] = view;
        bnd.samplers[0] = sampler_for_handle(handle);
        if (indexed) {
            uint64_t pal = efx_render_palette_texture();
            bnd.views[1] = view_for_handle(pal);
            bnd.samplers[1] = sampler_for_handle(pal);
        }
        sg_apply_bindings(&bnd);
        if (indexed) {
            idx_params_t u;
            memset(&u, 0, sizeof(u));
            u.pal_params[0] = (float)palette;
            sg_apply_uniforms(UB_idx_params, &(sg_range){.ptr = &u,
                                                         .size = sizeof(u)});
        }
        sg_draw(first, count, 1);
    }
}

/* BEGIN_TARGET: close the current pass and open the render target's; falls
 * back to the default surface when the target is not live (unreachable when
 * validation holds) */
static void switch_to_target(uint64_t target, const float clear[4],
                             int *cur_w, int *cur_h, uint64_t default_surface,
                             int use_post, int scene_w, int scene_h, int vw,
                             int vh) {
    sg_end_pass();
    pipe_rt *rt = (pipe_rt *)efx_render_target_native(target);
    if (rt) {
        sg_begin_pass(&(sg_pass){
            .action = pipe_pass_action(clear),
            .attachments = {.colors[0] = rt->color_att,
                            .depth_stencil = rt->depth_att},
        });
        *cur_w = rt->w;
        *cur_h = rt->h;
    } else {
        post_begin_pass(default_surface, clear);
        *cur_w = use_post ? scene_w : vw;
        *cur_h = use_post ? scene_h : vh;
    }
}

/* END_TARGET: close the render target's pass and reopen the default surface */
static void switch_to_default(const float clear[4], int *cur_w, int *cur_h,
                              uint64_t default_surface, int use_post,
                              int scene_w, int scene_h, int vw, int vh) {
    sg_end_pass();
    post_begin_pass(default_surface, clear);
    *cur_w = use_post ? scene_w : vw;
    *cur_h = use_post ? scene_h : vh;
}

/* F17: restore the full-surface scissor after a clipped 2D run. */
static void reset_scissor(int w, int h) {
    if (w > 0 && h > 0) {
        sg_apply_scissor_rect(0, 0, w, h, true);
    }
}

/* F17: apply a run's resolved surface-pixel scissor. The rect was computed
 * in top-left surface coordinates; a GL-family render target renders through
 * a y-flipped projection (`flip`), so its scissor y is mirrored too. Sokol's
 * origin_top_left=true handles the backend's framebuffer origin. Returns 0
 * for an empty clip (the caller skips the draw). */
static int apply_run_scissor(const efx_draw_run *run, int pass_w, int pass_h,
                             int flip) {
    int x = run->clip_x;
    int y = run->clip_y;
    int w = run->clip_w;
    int h = run->clip_h;
    if (w <= 0 || h <= 0 || pass_w <= 0 || pass_h <= 0) {
        return 0;
    }
    if (flip) {
        y = pass_h - (y + h);
    }
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > pass_w) {
        w = pass_w - x;
    }
    if (y + h > pass_h) {
        h = pass_h - y;
    }
    if (w <= 0 || h <= 0) {
        return 0;
    }
    sg_apply_scissor_rect(x, y, w, h, true);
    return 1;
}

/* F18: restore the full-pass viewport and scissor. */
static void reset_view(int w, int h) {
    if (w > 0 && h > 0) {
        sg_apply_viewport(0, 0, w, h, true);
        sg_apply_scissor_rect(0, 0, w, h, true);
    }
}

/* F18: apply a 3D record's resolved viewport and matching scissor. The rect
 * is in top-left surface coordinates; the GL render-target y-flip mirrors it
 * exactly like the F17 scissor. Returns 0 for an empty viewport. */
static int apply_viewport3d(const efx_viewport3d *vp, int pass_w, int pass_h,
                            int flip) {
    int x = vp->x;
    int y = vp->y;
    int w = vp->w;
    int h = vp->h;
    if (w <= 0 || h <= 0 || pass_w <= 0 || pass_h <= 0) {
        return 0;
    }
    if (flip) {
        y = pass_h - (y + h);
    }
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > pass_w) {
        w = pass_w - x;
    }
    if (y + h > pass_h) {
        h = pass_h - y;
    }
    if (w <= 0 || h <= 0) {
        return 0;
    }
    sg_apply_viewport(x, y, w, h, true);
    sg_apply_scissor_rect(x, y, w, h, true);
    return 1;
}

/* pass management (F5a/F5b): the default surface pass opens eagerly
 * (clear-only frames render exactly as before); BEGIN/END control records
 * switch between the default surface and render-target attachments. With post
 * active the default surface is the scene target; the chain resolves it to the
 * real default afterwards. Then interleave run draws and mesh records in
 * record order. */
static void play_records(const efx_record *records, int count,
                         const efx_draw_run *runs, int run_count,
                         const int *run_first, const int *run_verts,
                         const efx_billboard_run *bruns, int brun_count,
                         const int *brun_first, const int *brun_verts,
                         const efx_mesh_run *mruns, int mrun_count,
                         const int *boff, const int *bcnt, int use_post,
                         int scene_w, int scene_h, int vw, int vh,
                         uint64_t default_surface) {
    float frame_clear[4];
    efx_render_clear_color(frame_clear);
    int cur_w = use_post ? scene_w : vw;
    int cur_h = use_post ? scene_h : vh;
    post_begin_pass(default_surface, frame_clear);
    int run_i = 0;
    int brun_i = 0;
    int mrun_i = 0;
    P.trans_n = 0;
    for (int i = 0; i < count; i++) {
        const efx_record *r = &records[i];
        if (r->type == EFX_RECORD_BEGIN_TARGET) {
            /* a pass boundary ends the segment: composite its deferred
               blend surfaces before closing the pass */
            reset_view(cur_w, cur_h);
            flush_transparent(records, cur_w, cur_h);
            switch_to_target(r->u.begin_target.target, r->u.begin_target.clear,
                             &cur_w, &cur_h, default_surface, use_post,
                             scene_w, scene_h, vw, vh);
            continue;
        }
        if (r->type == EFX_RECORD_END_TARGET) {
            reset_view(cur_w, cur_h);
            flush_transparent(records, cur_w, cur_h);
            switch_to_default(frame_clear, &cur_w, &cur_h, default_surface,
                              use_post, scene_w, scene_h, vw, vh);
            continue;
        }
        if (r->type == EFX_RECORD_QUAD || r->type == EFX_RECORD_TRIANGLES) {
            if (run_i < run_count && runs[run_i].start == i) {
                const efx_draw_run *run = &runs[run_i];
                int flip = P.rt_flip && (use_post || r->target != 0);
                if (apply_run_scissor(run, cur_w, cur_h, flip)) {
                    draw_textured(0, run->blend, run->texture,
                                  run_first[run_i], run_verts[run_i],
                                  run->palette);
                }
                reset_scissor(cur_w, cur_h);
                run_i++;
                i += run->count - 1;
            }
        } else if (r->type == EFX_RECORD_MESH) {
            int flip = P.rt_flip && (use_post || r->target != 0);
            const efx_mesh_record *mr = &r->u.mesh;
            int shown = apply_viewport3d(&mr->viewport, cur_w, cur_h, flip);
            if (shown) {
                if (mrun_i < mrun_count && mruns[mrun_i].start == i) {
                    play_mesh_run(records, mruns[mrun_i].start,
                                  mruns[mrun_i].count, mr->viewport.aspect,
                                  flip, P.mesh_run_first[mrun_i]);
                    i += mruns[mrun_i].count - 1;
                    mrun_i++;
                } else {
                    play_mesh_record(mr, mr->viewport.aspect, flip, i);
                }
            } else if (mrun_i < mrun_count && mruns[mrun_i].start == i) {
                i += mruns[mrun_i].count - 1;
                mrun_i++;
            }
            reset_view(cur_w, cur_h);
        } else if (r->type == EFX_RECORD_BILLBOARD) {
            int flip = P.rt_flip && (use_post || r->target != 0);
            int shown = apply_viewport3d(&r->u.billboard.viewport, cur_w,
                                         cur_h, flip);
            if (shown && brun_i < brun_count && bruns[brun_i].start == i) {
                /* playback-quick-wins D4: quad_pip is today the identical
                   pipeline with depth compare ALWAYS instead of LESS_EQUAL,
                   so it serves depthTest:false billboards; revisit the
                   selection if the quad pipeline's depth state ever
                   diverges from test-only/no-write */
                draw_textured(bruns[brun_i].depth_test, bruns[brun_i].blend,
                              bruns[brun_i].texture, brun_first[brun_i],
                              brun_verts[brun_i], bruns[brun_i].palette);
                brun_i++;
                i += bruns[brun_i - 1].count - 1;
            } else if (brun_i < brun_count && bruns[brun_i].start == i) {
                if (!shown) {
                    i += bruns[brun_i].count - 1;
                }
                brun_i++;
            }
            reset_view(cur_w, cur_h);
        } else if (r->type == EFX_RECORD_PARTICLES && bcnt[i] > 0) {
            int flip = P.rt_flip && (use_post || r->target != 0);
            if (apply_viewport3d(&r->u.particles.viewport, cur_w, cur_h,
                                 flip)) {
                int space = efx_render_particles_space(r->u.particles.system);
                int blend = r->u.particles.blend;
                uint64_t tex =
                    efx_render_particles_texture(r->u.particles.system);
                draw_textured(space == EFX_SPACE_WORLD, blend, tex, boff[i],
                              bcnt[i], r->u.particles.palette);
            }
            reset_view(cur_w, cur_h);
        }
    }
    /* end of the final segment: composite any deferred blend surfaces */
    reset_view(cur_w, cur_h);
    flush_transparent(records, cur_w, cur_h);
    sg_end_pass();
    if (use_post) {
        run_post_chain(default_surface, scene_w, scene_h);
    }
}

void efx_pipeline_play(void) {
    if (!P.installed) {
        return;
    }
    P.frame_seq++;
    P.swapchain_valid = 0;
    /* coalesce palette changes and pending texture updates into one staging
       upload per dirty texture before any pass opens */
    efx_render_palette_sync();
    pipe_flush_texture_uploads();
    int count = 0;
    const efx_record *records = efx_render_records(&count);
    int run_count = 0;
    const efx_draw_run *runs = count > 0 ? efx_render_runs(&run_count) : NULL;
    if (run_count > 0 && !runs) {
        return;
    }

    int vw = 0, vh = 0;
    efx_render_viewport(&vw, &vh);

    /* 2D scratch sizing: quads and shape triangle batches are both emitted
       into the one strip buffer; 6 vertices per quad and 5 per triangle
       cover the bridge vertices */
    int quad_count = 0;
    int shape_tri_count = 0;
    for (int i = 0; i < count; i++) {
        if (records[i].type == EFX_RECORD_QUAD) {
            quad_count++;
        } else if (records[i].type == EFX_RECORD_TRIANGLES) {
            shape_tri_count += records[i].u.triangles.vertex_count / 3;
        }
    }
    if (!ensure_scratch(quad_count * 6 + shape_tri_count * 5 + 4)) {
        return;
    }
    int shape_vert_count = 0;
    const efx_shape_vertex *shape_verts =
        efx_render_shape_vertices(&shape_vert_count);
    (void)shape_vert_count;

    /* F2 playback: emit ALL 2D runs into one dynamic-buffer update
       (multiple updates per frame are unreliable on Metal/D3D11), then
       interleave run draws and mesh records in record order */
    if (!grow_int_pair(&P.run_first, &P.run_verts, &P.run_cap, run_count)) {
        return;
    }
    int *run_first = P.run_first;
    int *run_verts = P.run_verts;
    /* F5b: when a chain is set or the render scale is not 1, the default
       segment renders into the engine-owned implicit scene target (an RT),
       so its records need the GL-family RT y-flip too */
    int post_active = efx_render_post_active();
    int scene_w = vw, scene_h = vh;
    uint64_t scene = 0;
    if (post_active) {
        /* the scene target and the reported camera surface must agree; the
           renderer's surface-size helper carries the max-target clamp */
        efx_render_surface_size(&scene_w, &scene_h);
        scene = efx_render_post_scene_target(scene_w, scene_h);
    }
    int use_post = post_active && scene != 0;
    uint64_t default_surface = use_post ? scene : 0;

    int batch_verts = emit_2d_runs(records, runs, run_count, shape_verts,
                                   run_first, run_verts, use_post);

    /* F11: emit billboard and particle vertices after the quad batch (same
       vertex format; drawn with the billboard pipeline, run-batched) */
    int brun_count = 0;
    const efx_billboard_run *bruns =
        count > 0 ? efx_render_billboard_runs(&brun_count) : NULL;
    if (brun_count > 0 && !bruns) {
        return;
    }
    if (!grow_int_pair(&P.brun_first, &P.brun_verts, &P.brun_cap, brun_count)) {
        return;
    }
    if (!grow_int_pair(&P.rec_boff, &P.rec_bcnt, &P.rec_cap, count)) {
        return;
    }
    int *boff = P.rec_boff;
    int *bcnt = P.rec_bcnt;
    for (int i = 0; i < count; i++) {
        boff[i] = -1;
        bcnt[i] = 0;
    }
    int total = emit_billboards_and_particles(records, count, bruns, brun_count,
                                              P.brun_first, P.brun_verts, boff,
                                              bcnt, use_post, scene_w, scene_h,
                                              vw, vh, batch_verts);
    if (total < 0) {
        return;
    }
    upload_vertices(total);

    /* playback coalescing: pre-emit the instanced mesh runs once, before the
       first pass, mirroring the quad batch (one update per frame) */
    int mrun_count = 0;
    const efx_mesh_run *mruns =
        count > 0 ? efx_render_mesh_runs(&mrun_count) : NULL;
    if (mrun_count > 0 && !mruns) {
        return;
    }
    if (!prepare_mesh_instances(records, mruns, mrun_count, use_post, scene_w,
                                scene_h, vw, vh)) {
        return;
    }

    /* one depth-only light-space pass before the scene pass opens; no-op
       when shadows are disabled, no lit mesh exists, or nothing casts */
    shadow_play(records, count);

    play_records(records, count, runs, run_count, run_first, run_verts, bruns,
                 brun_count, P.brun_first, P.brun_verts, mruns, mrun_count,
                 boff, bcnt, use_post, scene_w, scene_h, vw, vh,
                 default_surface);
}

void efx_pipeline_shutdown(void) {
    if (!P.installed) {
        return;
    }
    for (int i = 0; i < 3; i++) {
        sg_destroy_pipeline(P.quad_pip[i]);
        sg_destroy_pipeline(P.bill_pip[i]);
        sg_destroy_pipeline(P.quad_idx_pip[i]);
        sg_destroy_pipeline(P.bill_idx_pip[i]);
        for (int w = 0; w < 2; w++) {
            sg_destroy_pipeline(P.mesh_pip[i][w]);
            sg_destroy_pipeline(P.mesh_pip_cw[i][w]);
            sg_destroy_pipeline(P.mesh_inst_pip[i][w]);
            sg_destroy_pipeline(P.mesh_inst_pip_cw[i][w]);
        }
    }
    for (int i = 0; i < POST_PROG_COUNT; i++) {
        sg_destroy_pipeline(P.post_pip[i]);
        sg_destroy_shader(P.post_shd[i]);
    }
    sg_destroy_pipeline(P.shadow_pip);
    sg_destroy_shader(P.shadow_shd);
    sg_destroy_sampler(P.shadow_smp);
    if (P.shadow_att.id != SG_INVALID_ID) sg_destroy_view(P.shadow_att);
    if (P.shadow_tex.id != SG_INVALID_ID) sg_destroy_view(P.shadow_tex);
    if (P.shadow_img.id != SG_INVALID_ID) sg_destroy_image(P.shadow_img);
    if (P.shadow_dummy_tex.id != SG_INVALID_ID)
        sg_destroy_view(P.shadow_dummy_tex);
    if (P.shadow_dummy_att.id != SG_INVALID_ID)
        sg_destroy_view(P.shadow_dummy_att);
    if (P.shadow_dummy_img.id != SG_INVALID_ID)
        sg_destroy_image(P.shadow_dummy_img);
    free(P.casters);
    sg_destroy_sampler(P.smp);
    sg_destroy_sampler(P.smp_nearest);
    for (int w = 0; w < 3; w++) {
        for (int f = 0; f < 2; f++) {
            for (int m = 0; m < 2; m++) {
                if (P.tex_smp[w][f][m].id != SG_INVALID_ID) {
                    sg_destroy_sampler(P.tex_smp[w][f][m]);
                }
            }
        }
    }
    pipe_clear_texture_uploads();
    if (P.stage_buf.id != SG_INVALID_ID) {
        sg_destroy_buffer(P.stage_buf);
    }
    free(P.stage_retired);
    free(P.uploads);
    sg_destroy_buffer(P.vbuf);
    sg_destroy_buffer(P.post_vbuf);
    sg_destroy_buffer(P.inst_vbuf);
    sg_destroy_shader(P.quad_shd);
    sg_destroy_shader(P.quad_idx_shd);
    sg_destroy_shader(P.mesh_shd);
    sg_destroy_shader(P.mesh_inst_shd);
    free(P.scratch);
    free(P.run_first);
    free(P.run_verts);
    free(P.brun_first);
    free(P.brun_verts);
    free(P.rec_boff);
    free(P.rec_bcnt);
    free(P.inst_scratch);
    free(P.mesh_run_first);
    memset(&P, 0, sizeof(P));
}
