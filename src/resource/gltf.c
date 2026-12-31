/*
 * glTF 2.0 static import (F6b). cgltf parses the container; this module
 * resolves external references through the F6a provider, maps one selected
 * mesh's primitives to engine MeshData surfaces, converts each material to
 * the fixed-function Phong material, decodes images, and creates textures
 * with their glTF samplers. Pure C (no quickjs/sokol).
 */
#include "resource/gltf.h"
#include "resource/image.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cgltf.h"

/* --------------------------------------------------- file path helpers */

static char *dup_cstr(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p) {
        memcpy(p, s, n);
    }
    return p;
}

/* collapse duplicate separators and drop "." components; keeps ".." so the
 * provider's traversal guard still sees (and rejects) escaping references */
static void normalize_path(char *p) {
    if (!p) {
        return;
    }
    for (char *q = p; *q; q++) {
        if (*q == '\\') {
            *q = '/';
        }
    }
    char *out = p;
    char *rd = p;
    while (*rd) {
        while (*rd == '/') {
            rd++;
        }
        char *start = rd;
        while (*rd && *rd != '/') {
            rd++;
        }
        size_t n = (size_t)(rd - start);
        if (n == 0) {
            break;
        }
        if (n == 1 && start[0] == '.') {
            continue;
        }
        if (out != p) {
            *out++ = '/';
        }
        memmove(out, start, n);
        out += n;
    }
    *out = '\0';
}

static int hex_val(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* in-place percent-decoding of a URI path segment */
static void decode_uri(char *uri) {
    char *out = uri;
    for (const char *p = uri; *p;) {
        int hi = p[1] ? hex_val((unsigned char)p[1]) : -1;
        int lo = p[2] ? hex_val((unsigned char)p[2]) : -1;
        if (p[0] == '%' && hi >= 0 && lo >= 0) {
            *out++ = (char)((hi << 4) | lo);
            p += 3;
        } else {
            *out++ = *p++;
        }
    }
    *out = '\0';
}

static cgltf_result gltf_file_read(const cgltf_memory_options *mo,
                                   const cgltf_file_options *fo,
                                   const char *path, cgltf_size *size,
                                   void **data) {
    (void)mo;
    efx_resource *res = (efx_resource *)fo->user_data;
    if (!res || !path) {
        return cgltf_result_file_not_found;
    }
    char *p = dup_cstr(path);
    if (!p) {
        return cgltf_result_out_of_memory;
    }
    normalize_path(p);
    size_t n = 0;
    int err = EFX_RESOURCE_OK;
    uint8_t *buf = efx_resource_read(res, p, &n, &err);
    free(p);
    if (!buf) {
        if (err == EFX_RESOURCE_ERR_NOMEM) {
            return cgltf_result_out_of_memory;
        }
        if (err == EFX_RESOURCE_ERR_IO) {
            return cgltf_result_io_error;
        }
        return cgltf_result_file_not_found;
    }
    *data = buf;
    *size = (cgltf_size)n;
    return cgltf_result_success;
}

static void gltf_file_release(const cgltf_memory_options *mo,
                              const cgltf_file_options *fo, void *data) {
    (void)mo;
    (void)fo;
    efx_resource_free(data);
}

/* ------------------------------------------------------ base64 / images */

static int b64_val(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static uint8_t *base64_decode(const char *in, size_t in_len, size_t *out_len) {
    size_t cap = (in_len / 4 + 1) * 3;
    uint8_t *out = malloc(cap ? cap : 1);
    if (!out) {
        return NULL;
    }
    size_t n = 0;
    unsigned acc = 0;
    int bits = 0;
    for (size_t i = 0; i < in_len; i++) {
        int c = (unsigned char)in[i];
        if (c == '=') {
            break;
        }
        int v = b64_val(c);
        if (v < 0) {
            continue; /* whitespace and line breaks are ignored */
        }
        acc = (acc << 6) | (unsigned)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[n++] = (uint8_t)((acc >> bits) & 0xFFu);
        }
    }
    *out_len = n;
    return out;
}

/* ---------------------------------------------------------------- context */

typedef struct {
    const cgltf_data *data;
    efx_resource *res;
    const char *gltf_path;
    /* decoded images (one per glTF image index, decoded once) */
    efx_image **images;
    char *image_state; /* 0 unknown, 1 ok, 2 failed */
    int image_count;
    /* created textures, deduped per (image, wrap, filter, mipmaps) */
    struct tex_entry {
        int image;
        int wrap;
        int filter;
        int mipmaps;
        uint64_t handle;
    } *tex;
    int tex_count;
    int tex_cap;
    int err;
} gltf_ctx;

static void ctx_free(gltf_ctx *c) {
    if (c->images) {
        for (int i = 0; i < c->image_count; i++) {
            efx_image_free(c->images[i]);
        }
        free(c->images);
    }
    free(c->image_state);
    free(c->tex);
    c->images = NULL;
    c->image_state = NULL;
    c->tex = NULL;
    c->tex_count = 0;
    c->tex_cap = 0;
}

/* destroy every texture this import created (failure cleanup; the render
 * layer defers/retains as needed) */
static void ctx_destroy_textures(gltf_ctx *c) {
    for (int i = 0; i < c->tex_count; i++) {
        if (c->tex[i].handle) {
            efx_render_texture_destroy(c->tex[i].handle);
            c->tex[i].handle = 0;
        }
    }
}

/* decode one glTF image (external file, data-URI, or buffer view) */
static efx_image *ctx_image(gltf_ctx *c, int idx) {
    if (idx < 0 || idx >= c->image_count) {
        return NULL;
    }
    if (c->image_state[idx] == 1) {
        return c->images[idx];
    }
    if (c->image_state[idx] == 2) {
        return NULL;
    }
    c->image_state[idx] = 2;
    const cgltf_image *img = &c->data->images[idx];
    efx_image *result = NULL;

    if (img->buffer_view) {
        const uint8_t *bytes = cgltf_buffer_view_data(img->buffer_view);
        if (bytes) {
            int e = EFX_IMAGE_OK;
            result = efx_image_decode(bytes, (size_t)img->buffer_view->size, &e);
            if (!result && e == EFX_IMAGE_ERR_NOMEM) {
                c->err = EFX_GLTF_ERR_NOMEM;
                return NULL;
            }
        }
    } else if (img->uri && strncmp(img->uri, "data:", 5) == 0) {
        const char *comma = strchr(img->uri, ',');
        if (comma) {
            const char *meta = img->uri + 5;
            int is_base64 = 0;
            for (const char *m = meta; m < comma; m++) {
                if (m[0] == ';' && m + 7 <= comma &&
                    strncmp(m, ";base64", 7) == 0) {
                    is_base64 = 1;
                }
            }
            if (is_base64) {
                size_t n = 0;
                uint8_t *bytes = base64_decode(comma + 1, strlen(comma + 1), &n);
                if (!bytes) {
                    c->err = EFX_GLTF_ERR_NOMEM;
                    return NULL;
                }
                int e = EFX_IMAGE_OK;
                result = efx_image_decode(bytes, n, &e);
                free(bytes);
                if (!result && e == EFX_IMAGE_ERR_NOMEM) {
                    c->err = EFX_GLTF_ERR_NOMEM;
                    return NULL;
                }
            }
        }
    } else if (img->uri) {
        /* external file resolved relative to the glTF path */
        const char *base = c->gltf_path;
        const char *slash = NULL;
        for (const char *p = base; *p; p++) {
            if (*p == '/') {
                slash = p;
            }
        }
        size_t dirlen = slash ? (size_t)(slash - base) + 1 : 0;
        size_t urilen = strlen(img->uri);
        char *path = malloc(dirlen + urilen + 1);
        if (!path) {
            c->err = EFX_GLTF_ERR_NOMEM;
            return NULL;
        }
        if (dirlen) {
            memcpy(path, base, dirlen);
        }
        memcpy(path + dirlen, img->uri, urilen + 1);
        decode_uri(path + dirlen);
        normalize_path(path);
        size_t n = 0;
        int e = EFX_RESOURCE_OK;
        uint8_t *bytes = efx_resource_read(c->res, path, &n, &e);
        free(path);
        if (bytes) {
            int ie = EFX_IMAGE_OK;
            result = efx_image_decode(bytes, n, &ie);
            efx_resource_free(bytes);
            if (!result && ie == EFX_IMAGE_ERR_NOMEM) {
                c->err = EFX_GLTF_ERR_NOMEM;
                return NULL;
            }
        }
    }

    if (!result) {
        c->err = EFX_GLTF_ERR_IMAGE;
        return NULL;
    }
    c->images[idx] = result;
    c->image_state[idx] = 1;
    return result;
}

/* glTF sampler -> engine wrap/filter (absent/unsupported values default) */
static int filter_is_nearest(cgltf_filter_type f) {
    return f == cgltf_filter_type_nearest ||
           f == cgltf_filter_type_nearest_mipmap_nearest ||
           f == cgltf_filter_type_nearest_mipmap_linear;
}

static int filter_is_known(cgltf_filter_type f) {
    return filter_is_nearest(f) || f == cgltf_filter_type_linear ||
           f == cgltf_filter_type_linear_mipmap_nearest ||
           f == cgltf_filter_type_linear_mipmap_linear;
}

static int sampler_wrap(const cgltf_sampler *s) {
    if (!s) {
        return EFX_TEX_WRAP_REPEAT;
    }
    if (s->wrap_s == cgltf_wrap_mode_clamp_to_edge) {
        return EFX_TEX_WRAP_CLAMP;
    }
    if (s->wrap_s == cgltf_wrap_mode_mirrored_repeat) {
        return EFX_TEX_WRAP_MIRROR;
    }
    return EFX_TEX_WRAP_REPEAT;
}

static int sampler_filter(const cgltf_sampler *s) {
    if (!s) {
        return EFX_FILTER_LINEAR;
    }
    if (filter_is_known(s->mag_filter)) {
        return filter_is_nearest(s->mag_filter) ? EFX_FILTER_NEAREST
                                                : EFX_FILTER_LINEAR;
    }
    if (filter_is_known(s->min_filter)) {
        return filter_is_nearest(s->min_filter) ? EFX_FILTER_NEAREST
                                                : EFX_FILTER_LINEAR;
    }
    return EFX_FILTER_LINEAR;
}

/* get-or-create the texture for a glTF texture view's texture */
static uint64_t ctx_texture(gltf_ctx *c, const cgltf_texture *t) {
    if (!t || !t->image) {
        return 0;
    }
    int image_idx = (int)cgltf_image_index(c->data, t->image);
    int wrap = sampler_wrap(t->sampler);
    int filter = sampler_filter(t->sampler);
    /* the importer always opts into the ADR 0034 CPU mip chain: imported
       textures are minified by real assets and have no script-facing toggle */
    int mipmaps = 1;
    for (int i = 0; i < c->tex_count; i++) {
        if (c->tex[i].image == image_idx && c->tex[i].wrap == wrap &&
            c->tex[i].filter == filter && c->tex[i].mipmaps == mipmaps) {
            return c->tex[i].handle;
        }
    }
    efx_image *img = ctx_image(c, image_idx);
    if (!img) {
        return 0;
    }
    uint64_t h = efx_render_texture_create(img->width, img->height,
                                           img->pixels, wrap, filter, mipmaps,
                                           0, EFX_TEX_FORMAT_RGBA8);
    if (!h) {
        c->err = EFX_GLTF_ERR_NOMEM;
        return 0;
    }
    if (c->tex_count >= c->tex_cap) {
        int cap = c->tex_cap ? c->tex_cap * 2 : 8;
        void *grown = realloc(c->tex, (size_t)cap * sizeof(*c->tex));
        if (!grown) {
            efx_render_texture_destroy(h);
            c->err = EFX_GLTF_ERR_NOMEM;
            return 0;
        }
        c->tex = grown;
        c->tex_cap = cap;
    }
    c->tex[c->tex_count].image = image_idx;
    c->tex[c->tex_count].wrap = wrap;
    c->tex[c->tex_count].filter = filter;
    c->tex[c->tex_count].mipmaps = mipmaps;
    c->tex[c->tex_count].handle = h;
    c->tex_count++;
    return h;
}

/* PBR -> Phong conversion (ADR 0032) */
static int material_from_gltf(gltf_ctx *c, const cgltf_material *gm,
                              efx_material *out) {
    efx_material_default(out);
    float base[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float metallic = 1.0f;
    float roughness = 1.0f;
    const cgltf_texture_view *base_tex = NULL;
    if (gm->has_pbr_metallic_roughness) {
        for (int i = 0; i < 4; i++) {
            base[i] = gm->pbr_metallic_roughness.base_color_factor[i];
        }
        metallic = gm->pbr_metallic_roughness.metallic_factor;
        roughness = gm->pbr_metallic_roughness.roughness_factor;
        base_tex = &gm->pbr_metallic_roughness.base_color_texture;
    }
    for (int i = 0; i < 4; i++) {
        out->diffuse[i] = base[i];
    }
    out->emissive[0] = gm->emissive_factor[0];
    out->emissive[1] = gm->emissive_factor[1];
    out->emissive[2] = gm->emissive_factor[2];
    out->emissive[3] = 1.0f;
    /* metallic selects the specular color: mix(black, baseColor, metallic) */
    for (int i = 0; i < 3; i++) {
        out->specular[i] = base[i] * metallic;
    }
    out->specular[3] = 1.0f;
    float rough = 1.0f - roughness;
    float shin = rough * rough * 128.0f;
    if (!(shin >= 1.0f)) {
        shin = 1.0f;
    }
    if (shin > 128.0f) {
        shin = 128.0f;
    }
    out->shininess = shin;

    /* alpha modes (material-alpha-modes): glTF OPAQUE (and absent) map to
       the engine default, MASK to the alpha-scissor path, BLEND to the
       transparent pass. The base color alpha lands in the diffuse channel
       alpha (clamped), which blend mode honors; opaque/mask ignore it. The
       fixed 0.5 mask threshold approximates any glTF alphaCutoff. */
    if (gm->alpha_mode == cgltf_alpha_mode_mask) {
        out->alpha_mode = EFX_ALPHA_MASK;
    } else if (gm->alpha_mode == cgltf_alpha_mode_blend) {
        out->alpha_mode = EFX_ALPHA_BLEND;
    }
    out->diffuse[3] = base[3] < 0.0f ? 0.0f : (base[3] > 1.0f ? 1.0f : base[3]);

    if (base_tex && base_tex->texture) {
        uint64_t h = ctx_texture(c, base_tex->texture);
        if (!h) {
            return c->err ? c->err : EFX_GLTF_ERR_IMAGE;
        }
        out->diffuse_map = h;
        if (gm->alpha_mode == cgltf_alpha_mode_mask) {
            out->alpha_mask = h;
        }
    }
    if (gm->emissive_texture.texture) {
        uint64_t h = ctx_texture(c, gm->emissive_texture.texture);
        if (!h) {
            return c->err ? c->err : EFX_GLTF_ERR_IMAGE;
        }
        out->emissive_map = h;
    }
    /* glTF occlusion is the red channel of its texture; map it onto the
       ambient channel as a scalar AO map, leaving the ambient colour
       inherited from the scene. texCoord 0/1 selects the UV set. */
    if (gm->occlusion_texture.texture &&
        gm->occlusion_texture.texcoord >= 0 &&
        gm->occlusion_texture.texcoord <= 1) {
        uint64_t h = ctx_texture(c, gm->occlusion_texture.texture);
        if (!h) {
            return c->err ? c->err : EFX_GLTF_ERR_IMAGE;
        }
        out->ambient_map = h;
        out->ambient_map_channel = 1;
        float strength = gm->occlusion_texture.scale;
        out->ambient_map_strength =
            strength < 0.0f ? 0.0f : (strength > 1.0f ? 1.0f : strength);
        out->ambient_map_uv = gm->occlusion_texture.texcoord;
    }
    return EFX_GLTF_OK;
}

/* --------------------------------------------------------- geometry */

static void surface_src_free(efx_surface_src *s) {
    free((void *)s->positions);
    free((void *)s->normals);
    free((void *)s->uvs);
    free((void *)s->uvs1);
    free((void *)s->colors);
    free((void *)s->joints);
    free((void *)s->weights);
    free((void *)s->indices);
    s->positions = NULL;
    s->normals = NULL;
    s->uvs = NULL;
    s->uvs1 = NULL;
    s->colors = NULL;
    s->joints = NULL;
    s->weights = NULL;
    s->indices = NULL;
    s->positions_len = 0;
    s->normals_len = 0;
    s->uvs_len = 0;
    s->uvs1_len = 0;
    s->colors_len = 0;
    s->joints_len = 0;
    s->weights_len = 0;
    s->indices_len = 0;
}

/* unpack any accessor into tightly packed floats (applies sparse data and
 * normalized integer conversion). out_len < 0 signals parse (-1) / nomem (-2) */
static float *accessor_floats(const cgltf_accessor *a, int *out_len) {
    *out_len = 0;
    if (!a || a->count == 0) {
        return NULL;
    }
    size_t comps = cgltf_num_components(a->type);
    size_t total = (size_t)a->count * comps;
    if (comps == 0 || total == 0 || total > 0x7fffffffu) {
        *out_len = -1;
        return NULL;
    }
    float *buf = malloc(total * sizeof(float));
    if (!buf) {
        *out_len = -2;
        return NULL;
    }
    if (cgltf_accessor_unpack_floats(a, buf, total) != (cgltf_size)total) {
        free(buf);
        *out_len = -1;
        return NULL;
    }
    *out_len = (int)total;
    return buf;
}

/* POSITION accessor -> s->positions; returns the glTF error code */
static int import_position(const cgltf_primitive *prim, efx_surface_src *s) {
    const cgltf_accessor *pa =
        cgltf_find_accessor(prim, cgltf_attribute_type_position, 0);
    if (!pa) {
        return EFX_GLTF_ERR_PARSE;
    }
    int len = 0;
    float *pos = accessor_floats(pa, &len);
    if (!pos) {
        return len == -2 ? EFX_GLTF_ERR_NOMEM : EFX_GLTF_ERR_PARSE;
    }
    if (len <= 0 || len % 3 != 0) {
        free(pos);
        return EFX_GLTF_ERR_PARSE;
    }
    s->positions = pos;
    s->positions_len = len;
    return EFX_GLTF_OK;
}

/* NORMAL accessor -> s->normals (absent is fine) */
static int import_normals(const cgltf_primitive *prim, efx_surface_src *s,
                          int vcount) {
    const cgltf_accessor *na =
        cgltf_find_accessor(prim, cgltf_attribute_type_normal, 0);
    if (!na) {
        return EFX_GLTF_OK;
    }
    int nlen = 0;
    float *nrm = accessor_floats(na, &nlen);
    if (!nrm) {
        return nlen == -2 ? EFX_GLTF_ERR_NOMEM : EFX_GLTF_ERR_PARSE;
    }
    if (nlen != vcount * 3) {
        free(nrm);
        return EFX_GLTF_ERR_PARSE;
    }
    s->normals = nrm;
    s->normals_len = nlen;
    return EFX_GLTF_OK;
}

/* TEXCOORD_<set> accessor -> s->uvs / s->uvs1 (absent is fine) */
static int import_uvs(const cgltf_primitive *prim, efx_surface_src *s,
                      int vcount, int set) {
    const cgltf_accessor *ua =
        cgltf_find_accessor(prim, cgltf_attribute_type_texcoord, set);
    if (!ua) {
        return EFX_GLTF_OK;
    }
    int ulen = 0;
    float *uv = accessor_floats(ua, &ulen);
    if (!uv) {
        return ulen == -2 ? EFX_GLTF_ERR_NOMEM : EFX_GLTF_ERR_PARSE;
    }
    if (ulen != vcount * 2) {
        free(uv);
        return EFX_GLTF_ERR_PARSE;
    }
    if (set == 1) {
        s->uvs1 = uv;
        s->uvs1_len = ulen;
    } else {
        s->uvs = uv;
        s->uvs_len = ulen;
    }
    return EFX_GLTF_OK;
}

/* COLOR_0 accessor -> RGBA8-normalized floats in s->colors (absent is fine) */
static int import_colors(const cgltf_primitive *prim, efx_surface_src *s,
                         int vcount) {
    const cgltf_accessor *ca =
        cgltf_find_accessor(prim, cgltf_attribute_type_color, 0);
    if (!ca) {
        return EFX_GLTF_OK;
    }
    size_t comps = cgltf_num_components(ca->type);
    if (comps != 3 && comps != 4) {
        return EFX_GLTF_ERR_PARSE;
    }
    int clen = 0;
    float *raw = accessor_floats(ca, &clen);
    if (!raw) {
        return clen == -2 ? EFX_GLTF_ERR_NOMEM : EFX_GLTF_ERR_PARSE;
    }
    if (clen / (int)comps != vcount) {
        free(raw);
        return EFX_GLTF_ERR_PARSE;
    }
    float *col = malloc((size_t)vcount * 4 * sizeof(float));
    if (!col) {
        free(raw);
        return EFX_GLTF_ERR_NOMEM;
    }
    for (int v = 0; v < vcount; v++) {
        col[v * 4] = raw[v * (int)comps];
        col[v * 4 + 1] = raw[v * (int)comps + 1];
        col[v * 4 + 2] = raw[v * (int)comps + 2];
        col[v * 4 + 3] = comps == 4 ? raw[v * 4 + 3] : 1.0f;
    }
    free(raw);
    s->colors = col;
    s->colors_len = vcount * 4;
    return EFX_GLTF_OK;
}

/* F6c: JOINTS_0 / WEIGHTS_0 -> four influences per vertex; the pair is
 * all-or-nothing and every component counts must match the vertices */
static int import_skin_attributes(const cgltf_primitive *prim,
                                  efx_surface_src *s, int vcount) {
    const cgltf_accessor *ja =
        cgltf_find_accessor(prim, cgltf_attribute_type_joints, 0);
    const cgltf_accessor *wa =
        cgltf_find_accessor(prim, cgltf_attribute_type_weights, 0);
    if ((ja != NULL) != (wa != NULL)) {
        return EFX_GLTF_ERR_PARSE;
    }
    if (!ja) {
        return EFX_GLTF_OK;
    }
    if (cgltf_num_components(ja->type) != EFX_JOINTS_PER_VERTEX ||
        (int)ja->count != vcount ||
        cgltf_num_components(wa->type) != EFX_WEIGHTS_PER_VERTEX ||
        (int)wa->count != vcount) {
        return EFX_GLTF_ERR_PARSE;
    }
    int jlen = 0;
    float *jraw = accessor_floats(ja, &jlen);
    if (!jraw) {
        return jlen == -2 ? EFX_GLTF_ERR_NOMEM : EFX_GLTF_ERR_PARSE;
    }
    if (jlen != vcount * EFX_JOINTS_PER_VERTEX) {
        free(jraw);
        return EFX_GLTF_ERR_PARSE;
    }
    uint32_t *joints = malloc((size_t)jlen * sizeof(uint32_t));
    if (!joints) {
        free(jraw);
        return EFX_GLTF_ERR_NOMEM;
    }
    for (int i = 0; i < jlen; i++) {
        /* u8/u16 component types unpack to exact small integral floats */
        float jf = jraw[i];
        if (!(jf >= 0.0f) || jf > 65535.0f || jf != (float)(int)jf) {
            free(jraw);
            free(joints);
            return EFX_GLTF_ERR_PARSE;
        }
        joints[i] = (uint32_t)jf;
    }
    free(jraw);
    int wlen = 0;
    float *weights = accessor_floats(wa, &wlen);
    if (!weights) {
        free(joints);
        return wlen == -2 ? EFX_GLTF_ERR_NOMEM : EFX_GLTF_ERR_PARSE;
    }
    if (wlen != vcount * EFX_WEIGHTS_PER_VERTEX) {
        free(joints);
        free(weights);
        return EFX_GLTF_ERR_PARSE;
    }
    for (int i = 0; i < wlen; i++) {
        if (!isfinite(weights[i])) {
            free(joints);
            free(weights);
            return EFX_GLTF_ERR_PARSE;
        }
    }
    s->joints = joints;
    s->joints_len = jlen;
    s->weights = weights;
    s->weights_len = wlen;
    return EFX_GLTF_OK;
}

/* index accessor -> s->indices (non-indexed primitives are fine) */
static int import_indices(const cgltf_primitive *prim, efx_surface_src *s,
                          int vcount) {
    if (!prim->indices) {
        return EFX_GLTF_OK;
    }
    size_t icount = prim->indices->count;
    if (icount % 3 != 0 || icount > 0x7fffffffu) {
        return EFX_GLTF_ERR_PARSE;
    }
    uint32_t *idx = malloc((icount ? icount : 1) * sizeof(uint32_t));
    if (!idx) {
        return EFX_GLTF_ERR_NOMEM;
    }
    for (size_t i = 0; i < icount; i++) {
        size_t v = cgltf_accessor_read_index(prim->indices, i);
        if (v >= (size_t)vcount) {
            free(idx);
            return EFX_GLTF_ERR_PARSE;
        }
        idx[i] = (uint32_t)v;
    }
    s->indices = idx;
    s->indices_len = (int)icount;
    return EFX_GLTF_OK;
}

static int build_surface(gltf_ctx *c, const cgltf_primitive *prim,
                         efx_surface_src *s) {
    (void)c;
    memset(s, 0, sizeof(*s));
    if (prim->type != cgltf_primitive_type_triangles) {
        return EFX_GLTF_ERR_PARSE;
    }
    int rc = import_position(prim, s);
    if (rc != EFX_GLTF_OK) {
        surface_src_free(s);
        return rc;
    }
    int vcount = s->positions_len / 3;

    rc = import_normals(prim, s, vcount);
    if (rc == EFX_GLTF_OK) rc = import_uvs(prim, s, vcount, 0);
    if (rc == EFX_GLTF_OK) rc = import_uvs(prim, s, vcount, 1);
    if (rc == EFX_GLTF_OK) rc = import_colors(prim, s, vcount);
    if (rc == EFX_GLTF_OK) rc = import_skin_attributes(prim, s, vcount);
    if (rc == EFX_GLTF_OK) rc = import_indices(prim, s, vcount);
    if (rc != EFX_GLTF_OK) {
        surface_src_free(s);
        return rc;
    }
    return EFX_GLTF_OK;
}

/* --------------------------------------------------------- F6c rig */

/* nearest ancestor of `node` that is one of the skin's joints, or -1 when the
 * joint is a root of the joint hierarchy (ADR 0033) */
static int joint_parent(const cgltf_data *data, const cgltf_node *node,
                        const int *joint_of_node) {
    for (const cgltf_node *p = node->parent; p; p = p->parent) {
        size_t idx = cgltf_node_index(data, p);
        if (idx < data->nodes_count && joint_of_node[idx] >= 0) {
            return joint_of_node[idx];
        }
    }
    return -1;
}

/* skin -> joint hierarchy + inverse bind matrices; identity-filled when the
 * accessor is absent (ADR 0033) */
static int build_skeleton(gltf_ctx *c, const cgltf_skin *skin, efx_rig *rig) {
    int n = (int)skin->joints_count;
    if (n <= 0) {
        return EFX_GLTF_OK; /* a skin with no joints contributes no skeleton */
    }
    rig->joint_count = n;
    rig->joint_nodes = malloc((size_t)n * sizeof(int));
    rig->joint_parents = malloc((size_t)n * sizeof(int));
    rig->joint_names = calloc((size_t)n, sizeof(char *));
    rig->inverse_bind = malloc((size_t)n * 16 * sizeof(float));
    int *joint_of_node = malloc((size_t)c->data->nodes_count * sizeof(int));
    if (!rig->joint_nodes || !rig->joint_parents || !rig->joint_names ||
        !rig->inverse_bind || !joint_of_node) {
        free(joint_of_node);
        return EFX_GLTF_ERR_NOMEM;
    }
    for (int j = 0; j < n; j++) {
        const char *name = skin->joints[j]->name;
        rig->joint_names[j] = dup_cstr(name ? name : "");
        if (!rig->joint_names[j]) {
            free(joint_of_node);
            return EFX_GLTF_ERR_NOMEM;
        }
    }
    for (size_t i = 0; i < c->data->nodes_count; i++) {
        joint_of_node[i] = -1;
    }
    for (int j = 0; j < n; j++) {
        size_t idx = cgltf_node_index(c->data, skin->joints[j]);
        rig->joint_nodes[j] = (int)idx;
        if (idx < c->data->nodes_count) {
            joint_of_node[idx] = j;
        }
    }
    for (int j = 0; j < n; j++) {
        rig->joint_parents[j] = joint_parent(c->data, skin->joints[j],
                                             joint_of_node);
    }
    free(joint_of_node);

    const cgltf_accessor *ibm = skin->inverse_bind_matrices;
    for (int j = 0; j < n; j++) {
        float *out = rig->inverse_bind + (size_t)j * 16;
        cgltf_bool ok = 0;
        if (ibm && ibm->type == cgltf_type_mat4 &&
            (cgltf_size)j < ibm->count) {
            ok = cgltf_accessor_read_float(ibm, (cgltf_size)j, out, 16);
        }
        if (!ok) {
            /* identity (column-major), per glTF when the accessor is absent */
            memset(out, 0, 16 * sizeof(float));
            out[0] = out[5] = out[10] = out[15] = 1.0f;
        }
    }
    return EFX_GLTF_OK;
}

/* stable internal clip name: the glTF name, or "clipN" when unnamed */
static char *clip_internal_name(const cgltf_animation *anim, int index) {
    if (anim->name && anim->name[0]) {
        return dup_cstr(anim->name);
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "clip%d", index);
    return dup_cstr(buf);
}

/* one glTF channel -> engine channel. Returns 0 imported, 1 skipped (out of
 * scope / malformed), -2 out of memory. */
static int build_channel(gltf_ctx *c, const cgltf_animation_channel *gc,
                         efx_anim_channel *ch) {
    if (!gc->target_node || !gc->sampler) {
        return 1;
    }
    int path;
    switch (gc->target_path) {
    case cgltf_animation_path_type_translation:
        path = EFX_ANIM_PATH_TRANSLATION;
        break;
    case cgltf_animation_path_type_rotation:
        path = EFX_ANIM_PATH_ROTATION;
        break;
    case cgltf_animation_path_type_scale:
        path = EFX_ANIM_PATH_SCALE;
        break;
    default:
        return 1; /* morph-target weights are out of scope */
    }
    const cgltf_animation_sampler *s = gc->sampler;
    if (!s->input || !s->output || s->input->count == 0) {
        return 1;
    }
    int components = path == EFX_ANIM_PATH_ROTATION ? 4 : 3;
    if ((int)cgltf_num_components(s->output->type) != components) {
        return 1;
    }
    int interp;
    if (s->interpolation == cgltf_interpolation_type_step) {
        interp = EFX_ANIM_INTERP_STEP;
    } else {
        /* LINEAR and CUBICSPLINE (approximated, tangents dropped) */
        interp = EFX_ANIM_INTERP_LINEAR;
    }
    int tlen = 0;
    float *times = accessor_floats(s->input, &tlen);
    if (!times) {
        return tlen == -2 ? -2 : 1;
    }
    int keyframes = (int)s->input->count;
    if (tlen != keyframes) {
        free(times);
        return 1;
    }
    int vlen = 0;
    float *raw = accessor_floats(s->output, &vlen);
    if (!raw) {
        free(times);
        return vlen == -2 ? -2 : 1;
    }
    /* CUBICSPLINE output stores in-tangent, value, out-tangent per keyframe;
     * keep the middle value and import linearly (ADR 0033) */
    int stride = s->interpolation == cgltf_interpolation_type_cubic_spline ? 3
                                                                            : 1;
    int total = keyframes * components * stride;
    if (vlen != total) {
        free(times);
        free(raw);
        return 1;
    }
    float *values = malloc((size_t)keyframes * components * sizeof(float));
    if (!values) {
        free(times);
        free(raw);
        return -2;
    }
    int base = stride == 3 ? 1 : 0;
    for (int k = 0; k < keyframes; k++) {
        int src = (k * stride + base) * components;
        for (int cc = 0; cc < components; cc++) {
            values[k * components + cc] = raw[src + cc];
        }
    }
    free(raw);
    ch->target_node = (int)cgltf_node_index(c->data, gc->target_node);
    ch->path = path;
    ch->interpolation = interp;
    ch->components = components;
    ch->times_len = keyframes;
    ch->values_len = keyframes * components;
    ch->times = times;
    ch->values = values;
    return 0;
}

/* Build the opaque rig payload: the selected mesh's node -> skin (first node
 * that both references the mesh and binds a skin) plus every animation clip.
 * Returns NULL with *err untouched when the asset carries no rig. */
static efx_rig *build_rig(gltf_ctx *c, const cgltf_mesh *mesh, int *err) {
    const cgltf_skin *skin = NULL;
    for (size_t i = 0; i < c->data->nodes_count; i++) {
        const cgltf_node *node = &c->data->nodes[i];
        if (node->mesh == mesh && node->skin) {
            skin = node->skin;
            break;
        }
    }
    if (!skin && c->data->animations_count == 0) {
        return NULL;
    }
    efx_rig *rig = calloc(1, sizeof(efx_rig));
    if (!rig) {
        *err = EFX_GLTF_ERR_NOMEM;
        return NULL;
    }
    if (skin) {
        int rc = build_skeleton(c, skin, rig);
        if (rc != EFX_GLTF_OK) {
            efx_rig_free(rig);
            *err = rc;
            return NULL;
        }
    }
    size_t acount = c->data->animations_count;
    if (acount > 0) {
        rig->clips = calloc(acount, sizeof(efx_animation_clip));
        if (!rig->clips) {
            efx_rig_free(rig);
            *err = EFX_GLTF_ERR_NOMEM;
            return NULL;
        }
        rig->clip_count = (int)acount;
        for (size_t a = 0; a < acount; a++) {
            const cgltf_animation *ga = &c->data->animations[a];
            efx_animation_clip *clip = &rig->clips[a];
            clip->name = clip_internal_name(ga, (int)a);
            if (!clip->name) {
                efx_rig_free(rig);
                *err = EFX_GLTF_ERR_NOMEM;
                return NULL;
            }
            size_t cc = ga->channels_count;
            clip->channels = calloc(cc ? cc : 1, sizeof(efx_anim_channel));
            if (!clip->channels) {
                efx_rig_free(rig);
                *err = EFX_GLTF_ERR_NOMEM;
                return NULL;
            }
            int n = 0;
            for (size_t k = 0; k < cc; k++) {
                int rc = build_channel(c, &ga->channels[k], &clip->channels[n]);
                if (rc == 0) {
                    n++;
                } else if (rc == -2) {
                    efx_rig_free(rig);
                    *err = EFX_GLTF_ERR_NOMEM;
                    return NULL;
                }
            }
            clip->channel_count = n;
        }
    }
    return rig;
}

/* ------------------------------------------------------------ F15 library */

/* one glTF channel -> external-library channel keyed by target node name;
 * unnamed targets are skipped (they cannot be rebound across files) */
static int build_library_channel(gltf_ctx *c,
                                 const cgltf_animation_channel *gc,
                                 efx_anim_lib_channel *out) {
    if (!gc->target_node || !gc->target_node->name ||
        !gc->target_node->name[0]) {
        return 1;
    }
    efx_anim_channel tmp;
    memset(&tmp, 0, sizeof(tmp));
    int rc = build_channel(c, gc, &tmp);
    if (rc != 0) {
        return rc;
    }
    out->target_name = dup_cstr(gc->target_node->name);
    if (!out->target_name) {
        free(tmp.times);
        free(tmp.values);
        return -2;
    }
    out->path = tmp.path;
    out->interpolation = tmp.interpolation;
    out->components = tmp.components;
    out->times_len = tmp.times_len;
    out->values_len = tmp.values_len;
    out->times = tmp.times;
    out->values = tmp.values;
    return 0;
}

static efx_animation_library *build_animation_library(gltf_ctx *c, int *err) {
    efx_animation_library *lib = calloc(1, sizeof(*lib));
    if (!lib) {
        if (err) *err = EFX_GLTF_ERR_NOMEM;
        return NULL;
    }
    size_t acount = c->data->animations_count;
    if (acount > 0) {
        lib->clips = calloc(acount, sizeof(efx_anim_lib_clip));
        if (!lib->clips) {
            efx_animation_library_free(lib);
            if (err) *err = EFX_GLTF_ERR_NOMEM;
            return NULL;
        }
        lib->clip_count = (int)acount;
        for (size_t a = 0; a < acount; a++) {
            const cgltf_animation *ga = &c->data->animations[a];
            efx_anim_lib_clip *clip = &lib->clips[a];
            clip->name = clip_internal_name(ga, (int)a);
            if (!clip->name) {
                efx_animation_library_free(lib);
                if (err) *err = EFX_GLTF_ERR_NOMEM;
                return NULL;
            }
            size_t cc = ga->channels_count;
            clip->channels = calloc(cc ? cc : 1,
                                    sizeof(efx_anim_lib_channel));
            if (!clip->channels) {
                efx_animation_library_free(lib);
                if (err) *err = EFX_GLTF_ERR_NOMEM;
                return NULL;
            }
            int n = 0;
            for (size_t k = 0; k < cc; k++) {
                int rc = build_library_channel(c, &ga->channels[k],
                                               &clip->channels[n]);
                if (rc == 0) {
                    n++;
                } else if (rc == -2) {
                    efx_animation_library_free(lib);
                    if (err) *err = EFX_GLTF_ERR_NOMEM;
                    return NULL;
                }
            }
            clip->channel_count = n;
        }
    }
    return lib;
}

/* ------------------------------------------------------------ importer */

/* parse the file, load its buffers and reject required extensions; returns 0
 * with *err set on failure */
static int open_gltf(efx_resource *res, const char *path, cgltf_data **out,
                     int *err) {
    cgltf_options options;
    memset(&options, 0, sizeof(options));
    options.file.read = gltf_file_read;
    options.file.release = gltf_file_release;
    options.file.user_data = res;

    cgltf_data *data = NULL;
    cgltf_result cr = cgltf_parse_file(&options, path, &data);
    if (cr != cgltf_result_success) {
        if (err) {
            *err = (cr == cgltf_result_file_not_found ||
                    cr == cgltf_result_io_error)
                       ? EFX_GLTF_ERR_IO
                       : EFX_GLTF_ERR_PARSE;
        }
        return 0;
    }
    cr = cgltf_load_buffers(&options, data, path);
    if (cr != cgltf_result_success) {
        cgltf_free(data);
        if (err) {
            *err = (cr == cgltf_result_file_not_found ||
                    cr == cgltf_result_io_error)
                       ? EFX_GLTF_ERR_IO
                       : EFX_GLTF_ERR_PARSE;
        }
        return 0;
    }
    if (data->extensions_required_count > 0) {
        cgltf_free(data);
        if (err) *err = EFX_GLTF_ERR_UNSUPPORTED;
        return 0;
    }
    *out = data;
    return 1;
}

/* select one mesh by name or index; returns NULL with *err set */
static const cgltf_mesh *select_mesh(const cgltf_data *data,
                                     const efx_gltf_mesh_opts *opts, int *err) {
    if (opts && opts->has_mesh && opts->is_name) {
        for (cgltf_size i = 0; i < data->meshes_count; i++) {
            if (data->meshes[i].name && opts->mesh_name &&
                strcmp(data->meshes[i].name, opts->mesh_name) == 0) {
                return &data->meshes[i];
            }
        }
        /* generated "meshN" names are selectable too (F15 enumeration) */
        const char *n = opts->mesh_name;
        if (n && strncmp(n, "mesh", 4) == 0 && n[4]) {
            char *end = NULL;
            long idx = strtol(n + 4, &end, 10);
            if (end && *end == '\0' && idx >= 0 &&
                (cgltf_size)idx < data->meshes_count) {
                return &data->meshes[idx];
            }
        }
        if (err) *err = EFX_GLTF_ERR_SELECTION;
        return NULL;
    }
    long index = (opts && opts->has_mesh) ? opts->mesh_index : 0;
    if (index < 0 || (cgltf_size)index >= data->meshes_count) {
        if (err) *err = EFX_GLTF_ERR_SELECTION;
        return NULL;
    }
    return &data->meshes[index];
}

/* build every primitive of the selected mesh; returns 0 with *err set and
 * any partially built surfaces freed */
static int build_surfaces(gltf_ctx *ctx, const cgltf_mesh *mesh,
                          efx_surface_src **out_srcs, int *out_count,
                          int *err) {
    int surface_count = (int)mesh->primitives_count;
    efx_surface_src *srcs = calloc((size_t)surface_count, sizeof(*srcs));
    if (!srcs) {
        if (err) *err = EFX_GLTF_ERR_NOMEM;
        return 0;
    }
    int rc = EFX_GLTF_OK;
    for (int i = 0; i < surface_count && rc == EFX_GLTF_OK; i++) {
        rc = build_surface(ctx, &mesh->primitives[i], &srcs[i]);
    }
    if (rc != EFX_GLTF_OK) {
        for (int i = 0; i < surface_count; i++) {
            surface_src_free(&srcs[i]);
        }
        free(srcs);
        if (err) *err = rc;
        return 0;
    }
    *out_srcs = srcs;
    *out_count = surface_count;
    return 1;
}

/* convert each primitive's glTF material onto the MeshData surface */
static int apply_materials(gltf_ctx *ctx, efx_meshdata *md,
                           const cgltf_mesh *mesh, int surface_count,
                           int *err) {
    for (int i = 0; i < surface_count; i++) {
        const cgltf_primitive *prim = &mesh->primitives[i];
        if (!prim->material) {
            continue; /* engine default material */
        }
        efx_material mat;
        int rc = material_from_gltf(ctx, prim->material, &mat);
        if (rc != EFX_GLTF_OK) {
            if (err) *err = rc;
            return 0;
        }
        efx_meshdata_set_material(md, i, &mat, 1);
    }
    return 1;
}

/* F6c: bundle the skin/clip payload into the MeshData (opaque) */
static int attach_rig(gltf_ctx *ctx, efx_meshdata *md, const cgltf_mesh *mesh,
                      int *err) {
    int rig_err = EFX_GLTF_OK;
    efx_rig *rig = build_rig(ctx, mesh, &rig_err);
    if (rig_err != EFX_GLTF_OK) {
        if (err) *err = rig_err;
        return 0;
    }
    if (rig) {
        efx_meshdata_set_rig(md, rig);
    }
    return 1;
}

struct efx_gltf_document {
    cgltf_data *data;
    efx_resource *res;
    char *path;
    gltf_ctx ctx;
    uint32_t generation;
    int alive;
};

efx_gltf_document *efx_gltf_document_open(efx_resource *res, const char *path,
                                          int *err) {
    if (err) *err = EFX_GLTF_OK;
    if (!res || !path || path[0] == '\0') {
        if (err) *err = EFX_GLTF_ERR_IO;
        return NULL;
    }
    cgltf_data *data = NULL;
    if (!open_gltf(res, path, &data, err)) {
        return NULL;
    }
    efx_gltf_document *doc = calloc(1, sizeof(*doc));
    if (!doc) {
        cgltf_free(data);
        if (err) *err = EFX_GLTF_ERR_NOMEM;
        return NULL;
    }
    doc->data = data;
    doc->res = res;
    doc->path = dup_cstr(path);
    if (!doc->path) {
        cgltf_free(data);
        free(doc);
        if (err) *err = EFX_GLTF_ERR_NOMEM;
        return NULL;
    }
    doc->ctx.data = data;
    doc->ctx.res = res;
    doc->ctx.gltf_path = doc->path;
    doc->ctx.image_count = (int)data->images_count;
    if (doc->ctx.image_count > 0) {
        doc->ctx.images = calloc((size_t)doc->ctx.image_count,
                                 sizeof(efx_image *));
        doc->ctx.image_state = calloc((size_t)doc->ctx.image_count, 1);
        if (!doc->ctx.images || !doc->ctx.image_state) {
            ctx_free(&doc->ctx);
            cgltf_free(data);
            free(doc->path);
            free(doc);
            if (err) *err = EFX_GLTF_ERR_NOMEM;
            return NULL;
        }
    }
    doc->generation = efx_resource_generation();
    doc->alive = 1;
    return doc;
}

void efx_gltf_document_destroy(efx_gltf_document *doc) {
    if (!doc) {
        return;
    }
    if (doc->alive) {
        /* extracted materials retain their maps; a destroy here only marks
         * unused/shared textures for release after the last binding */
        ctx_destroy_textures(&doc->ctx);
        ctx_free(&doc->ctx);
        cgltf_free(doc->data);
        free(doc->path);
        doc->alive = 0;
    }
    free(doc);
}

int efx_gltf_document_alive(const efx_gltf_document *doc) {
    return doc && doc->alive && doc->generation == efx_resource_generation();
}

int efx_gltf_document_mesh_count(const efx_gltf_document *doc) {
    return efx_gltf_document_alive(doc) ? (int)doc->data->meshes_count : -1;
}

const char *efx_gltf_document_mesh_name(const efx_gltf_document *doc, int i) {
    if (!efx_gltf_document_alive(doc) || i < 0 ||
        (cgltf_size)i >= doc->data->meshes_count) {
        return NULL;
    }
    const cgltf_mesh *m = &doc->data->meshes[i];
    if (m->name && m->name[0]) {
        return m->name;
    }
    static char buf[32];
    snprintf(buf, sizeof(buf), "mesh%d", i);
    return buf;
}

int efx_gltf_document_animation_count(const efx_gltf_document *doc) {
    return efx_gltf_document_alive(doc) ? (int)doc->data->animations_count : -1;
}

const char *efx_gltf_document_animation_name(const efx_gltf_document *doc,
                                             int i) {
    if (!efx_gltf_document_alive(doc) || i < 0 ||
        (cgltf_size)i >= doc->data->animations_count) {
        return NULL;
    }
    const cgltf_animation *a = &doc->data->animations[i];
    if (a->name && a->name[0]) {
        return a->name;
    }
    static char buf[32];
    snprintf(buf, sizeof(buf), "clip%d", i);
    return buf;
}

efx_meshdata *efx_gltf_document_meshdata(efx_gltf_document *doc,
                                         const efx_gltf_mesh_opts *opts,
                                         int *err) {
    if (err) *err = EFX_GLTF_OK;
    if (!efx_gltf_document_alive(doc)) {
        if (err) *err = EFX_GLTF_ERR_IO;
        return NULL;
    }
    const cgltf_mesh *mesh = select_mesh(doc->data, opts, err);
    if (!mesh) {
        return NULL;
    }
    if (mesh->primitives_count < 1 ||
        mesh->primitives_count > EFX_MESH_MAX_SURFACES) {
        if (err) *err = EFX_GLTF_ERR_CAP;
        return NULL;
    }
    efx_surface_src *srcs = NULL;
    int surface_count = 0;
    if (!build_surfaces(&doc->ctx, mesh, &srcs, &surface_count, err)) {
        return NULL;
    }
    int merr = 0;
    efx_meshdata *md = efx_meshdata_create(srcs, surface_count, &merr);
    for (int i = 0; i < surface_count; i++) {
        surface_src_free(&srcs[i]);
    }
    free(srcs);
    if (!md) {
        if (err) {
            *err = (merr == EFX_MESHERR_NOMEM) ? EFX_GLTF_ERR_NOMEM
                                               : EFX_GLTF_ERR_PARSE;
        }
        return NULL;
    }
    if (!apply_materials(&doc->ctx, md, mesh, surface_count, err)) {
        efx_meshdata_destroy(md);
        return NULL;
    }
    if (!attach_rig(&doc->ctx, md, mesh, err)) {
        efx_meshdata_destroy(md);
        return NULL;
    }
    return md;
}

efx_animation_library *efx_gltf_document_animation_library(
    efx_gltf_document *doc, int *err) {
    if (err) *err = EFX_GLTF_OK;
    if (!efx_gltf_document_alive(doc)) {
        if (err) *err = EFX_GLTF_ERR_IO;
        return NULL;
    }
    return build_animation_library(&doc->ctx, err);
}

efx_meshdata *efx_gltf_load_meshdata(efx_resource *res, const char *path,
                                     const efx_gltf_mesh_opts *opts, int *err) {
    efx_gltf_document *doc = efx_gltf_document_open(res, path, err);
    if (!doc) {
        return NULL;
    }
    efx_meshdata *md = efx_gltf_document_meshdata(doc, opts, err);
    efx_gltf_document_destroy(doc);
    return md;
}

efx_animation_library *efx_gltf_load_animation_library(efx_resource *res,
                                                       const char *path,
                                                       int *err) {
    efx_gltf_document *doc = efx_gltf_document_open(res, path, err);
    if (!doc) {
        return NULL;
    }
    efx_animation_library *lib =
        efx_gltf_document_animation_library(doc, err);
    efx_gltf_document_destroy(doc);
    return lib;
}
