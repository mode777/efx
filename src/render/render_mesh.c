#include "render_internal.h"

#include <float.h>

efx_meshdata *efx_meshdata_create(const efx_surface_src *src, int count,
                                  int *err) {
    if (err) *err = EFX_MESHERR_OK;
    if (count < 1 || count > EFX_MESH_MAX_SURFACES) {
        if (err) *err = EFX_MESHERR_COUNT;
        return NULL;
    }
    for (int i = 0; i < count; i++) {
        const efx_surface_src *s = &src[i];
        if (s->positions_len <= 0 || s->positions_len % 3 != 0) {
            if (err) *err = EFX_MESHERR_LEN;
            return NULL;
        }
        if (s->normals_len % 3 != 0 || s->uvs_len % 2 != 0 ||
            s->uvs1_len % 2 != 0 || s->colors_len % 4 != 0) {
            if (err) *err = EFX_MESHERR_LEN;
            return NULL;
        }
        int vcount = s->positions_len / 3;
        if ((s->normals_len && s->normals_len / 3 != vcount) ||
            (s->uvs_len && s->uvs_len / 2 != vcount) ||
            (s->uvs1_len && s->uvs1_len / 2 != vcount) ||
            (s->colors_len && s->colors_len / 4 != vcount)) {
            if (err) *err = EFX_MESHERR_LEN;
            return NULL;
        }
        /* F6c: joints and weights are an all-or-nothing pair, four
         * influences per vertex (glTF JOINTS_0 / WEIGHTS_0) */
        if ((s->joints_len == 0) != (s->weights_len == 0)) {
            if (err) *err = EFX_MESHERR_LEN;
            return NULL;
        }
        if (s->joints_len &&
            (s->joints_len != vcount * EFX_JOINTS_PER_VERTEX ||
             s->weights_len != vcount * EFX_WEIGHTS_PER_VERTEX)) {
            if (err) *err = EFX_MESHERR_LEN;
            return NULL;
        }
        if (s->indices_len % 3 != 0) {
            if (err) *err = EFX_MESHERR_LEN;
            return NULL;
        }
        if (s->indices_len == 0 && vcount % 3 != 0) {
            /* non-indexed surfaces draw as a triangle list */
            if (err) *err = EFX_MESHERR_LEN;
            return NULL;
        }
        for (int j = 0; j < s->indices_len; j++) {
            if ((size_t)s->indices[j] >= (size_t)vcount) {
                if (err) *err = EFX_MESHERR_INDEX;
                return NULL;
            }
        }
    }

    efx_meshdata *md = calloc(1, sizeof(efx_meshdata));
    if (!md) {
        if (err) *err = EFX_MESHERR_NOMEM;
        return NULL;
    }
    md->surface_count = count;
    md->surfaces = calloc((size_t)count, sizeof(efx_surface));
    if (!md->surfaces) {
        free(md);
        if (err) *err = EFX_MESHERR_NOMEM;
        return NULL;
    }
    for (int i = 0; i < count; i++) {
        const efx_surface_src *s = &src[i];
        efx_surface *d = &md->surfaces[i];
        d->vertex_count = s->positions_len / 3;
        d->index_count = s->indices_len;
        size_t fb = sizeof(float);
        d->positions = malloc((size_t)s->positions_len * fb);
        if (d->positions) memcpy(d->positions, s->positions,
                                 (size_t)s->positions_len * fb);
        if (s->normals_len) {
            d->normals = malloc((size_t)s->normals_len * fb);
            if (d->normals) memcpy(d->normals, s->normals,
                                   (size_t)s->normals_len * fb);
        }
        if (s->uvs_len) {
            d->uvs = malloc((size_t)s->uvs_len * fb);
            if (d->uvs) memcpy(d->uvs, s->uvs, (size_t)s->uvs_len * fb);
        }
        if (s->uvs1_len) {
            d->uvs1 = malloc((size_t)s->uvs1_len * fb);
            if (d->uvs1) memcpy(d->uvs1, s->uvs1, (size_t)s->uvs1_len * fb);
        }
        if (s->colors_len) {
            d->colors = malloc((size_t)s->colors_len * fb);
            if (d->colors) memcpy(d->colors, s->colors,
                                  (size_t)s->colors_len * fb);
        }
        if (s->joints_len) {
            d->joints = malloc((size_t)s->joints_len * sizeof(uint32_t));
            if (d->joints) memcpy(d->joints, s->joints,
                                  (size_t)s->joints_len * sizeof(uint32_t));
            d->weights = malloc((size_t)s->weights_len * fb);
            if (d->weights) memcpy(d->weights, s->weights,
                                   (size_t)s->weights_len * fb);
        }
        if (s->indices_len) {
            d->indices = malloc((size_t)s->indices_len * sizeof(uint32_t));
            if (d->indices) memcpy(d->indices, s->indices,
                                   (size_t)s->indices_len * sizeof(uint32_t));
        }
        int bad = (s->positions_len && !d->positions) ||
                  (s->normals_len && !d->normals) ||
                  (s->uvs_len && !d->uvs) ||
                  (s->uvs1_len && !d->uvs1) ||
                  (s->colors_len && !d->colors) ||
                  (s->joints_len && (!d->joints || !d->weights)) ||
                  (s->indices_len && !d->indices);
        if (bad) {
            efx_meshdata_destroy(md);
            if (err) *err = EFX_MESHERR_NOMEM;
            return NULL;
        }
    }
    efx_meshdata_compute_bounds(md);
    return md;
}

void efx_meshdata_destroy(efx_meshdata *md) {
    if (!md) {
        return;
    }
    if (md->surfaces) {
        for (int i = 0; i < md->surface_count; i++) {
            efx_surface *s = &md->surfaces[i];
            material_release_maps(&s->material);
            free(s->positions);
            free(s->normals);
            free(s->uvs);
            free(s->uvs1);
            free(s->colors);
            free(s->joints);
            free(s->weights);
            free(s->indices);
        }
        free(md->surfaces);
    }
    efx_rig_free(md->rig);
    free(md);
}

void efx_meshdata_compute_bounds(efx_meshdata *md) {
    if (!md || md->surface_count < 1) {
        return;
    }
    float mn[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
    float mx[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    for (int i = 0; i < md->surface_count; i++) {
        const efx_surface *s = &md->surfaces[i];
        for (int v = 0; v < s->vertex_count; v++) {
            const float *p = &s->positions[(size_t)v * 3];
            for (int c = 0; c < 3; c++) {
                if (p[c] < mn[c]) mn[c] = p[c];
                if (p[c] > mx[c]) mx[c] = p[c];
            }
        }
    }
    memcpy(md->bounds_min, mn, sizeof(mn));
    memcpy(md->bounds_max, mx, sizeof(mx));
}

void efx_meshdata_set_bounds(efx_meshdata *md, const float bmin[3],
                             const float bmax[3]) {
    if (!md || !bmin || !bmax) {
        return;
    }
    memcpy(md->bounds_min, bmin, sizeof(md->bounds_min));
    memcpy(md->bounds_max, bmax, sizeof(md->bounds_max));
}

/* ------------------------------------------------------ F6c rig payload */

void efx_rig_free(efx_rig *rig) {
    if (!rig) {
        return;
    }
    if (rig->clips) {
        for (int i = 0; i < rig->clip_count; i++) {
            efx_animation_clip *c = &rig->clips[i];
            if (c->channels) {
                for (int j = 0; j < c->channel_count; j++) {
                    free(c->channels[j].times);
                    free(c->channels[j].values);
                }
                free(c->channels);
            }
            free(c->name);
            free(c->library);
        }
        free(rig->clips);
    }
    if (rig->joint_names) {
        for (int j = 0; j < rig->joint_count; j++) {
            free(rig->joint_names[j]);
        }
        free(rig->joint_names);
    }
    free(rig->joint_nodes);
    free(rig->joint_parents);
    free(rig->inverse_bind);
    free(rig);
}

void efx_animation_library_free(efx_animation_library *lib) {
    if (!lib) {
        return;
    }
    if (lib->clips) {
        for (int i = 0; i < lib->clip_count; i++) {
            efx_anim_lib_clip *c = &lib->clips[i];
            if (c->channels) {
                for (int j = 0; j < c->channel_count; j++) {
                    free(c->channels[j].target_name);
                    free(c->channels[j].times);
                    free(c->channels[j].values);
                }
                free(c->channels);
            }
            free(c->name);
        }
        free(lib->clips);
    }
    free(lib);
}

float efx_animation_library_clip_duration(const efx_animation_library *lib,
                                          int clip_index) {
    if (!lib || clip_index < 0 || clip_index >= lib->clip_count) {
        return 0.0f;
    }
    const efx_anim_lib_clip *clip = &lib->clips[clip_index];
    float duration = 0.0f;
    for (int i = 0; i < clip->channel_count; i++) {
        const efx_anim_lib_channel *ch = &clip->channels[i];
        if (ch->times && ch->times_len > 0) {
            float last = ch->times[ch->times_len - 1];
            if (last > duration) {
                duration = last;
            }
        }
    }
    return duration;
}

static float *clone_floats(const float *src, int n) {
    if (!src || n <= 0) {
        return NULL;
    }
    float *buf = malloc((size_t)n * sizeof(float));
    if (buf) {
        memcpy(buf, src, (size_t)n * sizeof(float));
    }
    return buf;
}

static int *clone_ints(const int *src, int n) {
    if (!src || n <= 0) {
        return NULL;
    }
    int *buf = malloc((size_t)n * sizeof(int));
    if (buf) {
        memcpy(buf, src, (size_t)n * sizeof(int));
    }
    return buf;
}

static char *clone_cstr(const char *s) {
    if (!s) {
        return NULL;
    }
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p) {
        memcpy(p, s, n);
    }
    return p;
}

/* deep copy; a Mesh owns its own rig, independent of the MeshData */
static efx_rig *efx_rig_clone(const efx_rig *src) {
    if (!src) {
        return NULL;
    }
    efx_rig *r = calloc(1, sizeof(efx_rig));
    if (!r) {
        return NULL;
    }
    r->joint_count = src->joint_count;
    r->joint_nodes = clone_ints(src->joint_nodes, src->joint_count);
    r->joint_parents = clone_ints(src->joint_parents, src->joint_count);
    r->inverse_bind = clone_floats(src->inverse_bind, src->joint_count * 16);
    if (src->joint_count && (!r->joint_nodes || !r->joint_parents ||
                             !r->inverse_bind)) {
        efx_rig_free(r);
        return NULL;
    }
    if (src->joint_count && src->joint_names) {
        r->joint_names = calloc((size_t)src->joint_count, sizeof(char *));
        if (!r->joint_names) {
            efx_rig_free(r);
            return NULL;
        }
        for (int j = 0; j < src->joint_count; j++) {
            r->joint_names[j] = clone_cstr(src->joint_names[j] ?
                                           src->joint_names[j] : "");
            if (!r->joint_names[j]) {
                efx_rig_free(r);
                return NULL;
            }
        }
    }
    r->clip_count = src->clip_count;
    if (src->clip_count > 0) {
        r->clips = calloc((size_t)src->clip_count, sizeof(efx_animation_clip));
        if (!r->clips) {
            efx_rig_free(r);
            return NULL;
        }
        for (int i = 0; i < src->clip_count; i++) {
            const efx_animation_clip *sc = &src->clips[i];
            efx_animation_clip *dc = &r->clips[i];
            if (sc->name) {
                size_t n = strlen(sc->name) + 1;
                dc->name = malloc(n);
                if (!dc->name) {
                    efx_rig_free(r);
                    return NULL;
                }
                memcpy(dc->name, sc->name, n);
            }
            if (sc->library) {
                dc->library = clone_cstr(sc->library);
                if (!dc->library) {
                    efx_rig_free(r);
                    return NULL;
                }
            }
            dc->channel_count = sc->channel_count;
            if (sc->channel_count > 0) {
                dc->channels = calloc((size_t)sc->channel_count,
                                      sizeof(efx_anim_channel));
                if (!dc->channels) {
                    efx_rig_free(r);
                    return NULL;
                }
                for (int j = 0; j < sc->channel_count; j++) {
                    const efx_anim_channel *scn = &sc->channels[j];
                    efx_anim_channel *dcn = &dc->channels[j];
                    *dcn = *scn;
                    dcn->times = clone_floats(scn->times, scn->times_len);
                    dcn->values = clone_floats(scn->values, scn->values_len);
                    if ((scn->times_len && !dcn->times) ||
                        (scn->values_len && !dcn->values)) {
                        efx_rig_free(r);
                        return NULL;
                    }
                }
            }
        }
    }
    return r;
}

void efx_meshdata_set_rig(efx_meshdata *md, efx_rig *rig) {
    if (!md) {
        efx_rig_free(rig);
        return;
    }
    efx_rig_free(md->rig);
    md->rig = rig;
}

void efx_meshdata_set_material(efx_meshdata *md, int index,
                               const efx_material *mat, int has) {
    if (!md || index < 0 || index >= md->surface_count) {
        return;
    }
    efx_surface *s = &md->surfaces[index];
    material_release_maps(&s->material);
    if (has && mat) {
        s->material = *mat;
        s->has_material = 1;
        material_retain_maps(&s->material);
    } else {
        s->has_material = 0;
        efx_material_default(&s->material);
    }
}

/* ------------------------------------------------------------- meshes */

/* build the interleaved GPU layout into a pending block: one
 * backing allocation holding every surface's interleaved vertices followed
 * by its indices; p->surfs points into it */
static int pending_build(mesh_pending *p, const efx_meshdata *md) {
    if (!md || md->surface_count < 1 ||
        md->surface_count > EFX_MESH_MAX_SURFACES) {
        return EFX_RENDER_ERR_NOMEM;
    }
    size_t floats = 0;
    for (int i = 0; i < md->surface_count; i++) {
        floats += (size_t)md->surfaces[i].vertex_count * 14;
    }
    /* non-indexed surfaces draw through a synthesized identity index
       buffer (the pipeline is always-indexed; see pipeline.c) */
    size_t index_words = 0;
    for (int i = 0; i < md->surface_count; i++) {
        const efx_surface *s = &md->surfaces[i];
        index_words += s->index_count ? (size_t)s->index_count
                                      : (size_t)s->vertex_count;
    }
    size_t total_words = floats + index_words;
    p->data = malloc(total_words * sizeof(uint32_t));
    p->surfs = calloc((size_t)md->surface_count, sizeof(efx_mesh_gpu_surface));
    if (!p->data || !p->surfs) {
        free(p->data);
        free(p->surfs);
        p->data = NULL;
        p->surfs = NULL;
        return EFX_RENDER_ERR_NOMEM;
    }
    uint32_t *w = (uint32_t *)p->data;
    for (int i = 0; i < md->surface_count; i++) {
        const efx_surface *s = &md->surfaces[i];
        efx_mesh_gpu_surface *g = &p->surfs[i];
        g->vertex_count = s->vertex_count;
        g->index_count = s->index_count ? s->index_count : s->vertex_count;
        g->interleaved = (const float *)w;
        g->skinned = (md->rig != NULL && s->joints != NULL) ? 1 : 0;
        /* defaults: normal +z, uv 0, uv1 = uv0, color white */
        for (int v = 0; v < s->vertex_count; v++) {
            float *dst = (float *)w + v * 14;
            dst[0] = s->positions[v * 3];
            dst[1] = s->positions[v * 3 + 1];
            dst[2] = s->positions[v * 3 + 2];
            if (s->normals) {
                dst[3] = s->normals[v * 3];
                dst[4] = s->normals[v * 3 + 1];
                dst[5] = s->normals[v * 3 + 2];
            } else {
                dst[3] = 0.0f;
                dst[4] = 0.0f;
                dst[5] = 1.0f;
            }
            if (s->uvs) {
                dst[6] = s->uvs[v * 2];
                dst[7] = s->uvs[v * 2 + 1];
            } else {
                dst[6] = 0.0f;
                dst[7] = 0.0f;
            }
            if (s->uvs1) {
                dst[8] = s->uvs1[v * 2];
                dst[9] = s->uvs1[v * 2 + 1];
            } else {
                dst[8] = dst[6];
                dst[9] = dst[7];
            }
            if (s->colors) {
                dst[10] = s->colors[v * 4];
                dst[11] = s->colors[v * 4 + 1];
                dst[12] = s->colors[v * 4 + 2];
                dst[13] = s->colors[v * 4 + 3];
            } else {
                dst[10] = 1.0f;
                dst[11] = 1.0f;
                dst[12] = 1.0f;
                dst[13] = 1.0f;
            }
        }
        w += (size_t)s->vertex_count * 14;
        if (s->indices) {
            g->indices = (const uint32_t *)w;
            memcpy(w, s->indices, (size_t)s->index_count * sizeof(uint32_t));
            w += s->index_count;
        } else {
            g->indices = (const uint32_t *)w;
            for (int j = 0; j < s->vertex_count; j++) {
                *w++ = (uint32_t)j;
            }
        }
    }
    p->count = md->surface_count;
    return EFX_RENDER_OK;
}

void mesh_materials_free(mesh_slot *m);

void pending_free(mesh_pending *p) {
    free(p->data);
    free(p->surfs);
    p->data = NULL;
    p->surfs = NULL;
    p->count = 0;
}

/* reuse a released slot (generation bump invalidates stale handles), else grow */
static mesh_slot *mesh_slot_acquire(void) {
    for (int i = 0; i < R.mesh_count; i++) {
        if (!R.meshes[i].used) {
            return &R.meshes[i];
        }
    }
    if (R.mesh_count >= R.mesh_cap) {
        if (!pool_grow((void **)&R.meshes, &R.mesh_cap, R.mesh_count + 1,
                       sizeof(mesh_slot), 16)) {
            return NULL;
        }
    }
    mesh_slot *m = &R.meshes[R.mesh_count];
    memset(m, 0, sizeof(*m));
    return m;
}

static void mesh_skin_state_free(const efx_meshdata *md, float **posed,
                                 int *vert_count, uint32_t **joints,
                                 float **weights) {
    for (int i = 0; i < md->surface_count; i++) {
        if (posed) free(posed[i]);
        if (joints) free(joints[i]);
        if (weights) free(weights[i]);
    }
    free(posed);
    free(joints);
    free(weights);
    free(vert_count);
}

/* F7: each skinned surface owns a posed CPU array seeded from the bind pose;
 * the interleaved bind copy stays owned by the mesh, and the joints/weights
 * attributes are retained for posing */
static int mesh_build_skin_state(const efx_meshdata *md,
                                 const mesh_pending *pending, float ***out_posed,
                                 int **out_vert_count, uint32_t ***out_joints,
                                 float ***out_weights) {
    int n = md->surface_count;
    float **posed = calloc((size_t)n, sizeof(float *));
    int *vert_count = calloc((size_t)n, sizeof(int));
    uint32_t **joints = calloc((size_t)n, sizeof(uint32_t *));
    float **weights = calloc((size_t)n, sizeof(float *));
    if (!posed || !vert_count || !joints || !weights) {
        mesh_skin_state_free(md, posed, vert_count, joints, weights);
        return -1;
    }
    for (int i = 0; i < n; i++) {
        const efx_surface *s = &md->surfaces[i];
        vert_count[i] = s->vertex_count;
        if (!pending->surfs[i].skinned) {
            continue;
        }
        size_t bytes = (size_t)s->vertex_count * 14 * sizeof(float);
        posed[i] = malloc(bytes);
        size_t infl = (size_t)s->vertex_count * 4;
        joints[i] = malloc(infl * sizeof(uint32_t));
        weights[i] = malloc(infl * sizeof(float));
        if (!posed[i] || !joints[i] || !weights[i]) {
            mesh_skin_state_free(md, posed, vert_count, joints, weights);
            return -1;
        }
        memcpy(posed[i], pending->surfs[i].interleaved, bytes);
        memcpy(joints[i], s->joints, infl * sizeof(uint32_t));
        memcpy(weights[i], s->weights, infl * sizeof(float));
    }
    *out_posed = posed;
    *out_vert_count = vert_count;
    *out_joints = joints;
    *out_weights = weights;
    return 0;
}

/* F15 mesh library slots: the empty name is the default slot; slot order is
 * insertion order, with the default slot created for a rigged mesh. */
static int mesh_library_find(const mesh_slot *m, const char *name) {
    if (!m || !name) {
        return -1;
    }
    for (int i = 0; i < m->library_count; i++) {
        if (m->library_names[i] && strcmp(m->library_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

static int mesh_library_add(mesh_slot *m, const char *name) {
    if (mesh_library_find(m, name) >= 0) {
        return 0;
    }
    char **grown = realloc(m->library_names,
                           (size_t)(m->library_count + 1) * sizeof(char *));
    if (!grown) {
        return -1;
    }
    m->library_names = grown;
    char *copy = clone_cstr(name);
    if (!copy) {
        return -1;
    }
    m->library_names[m->library_count++] = copy;
    return 0;
}

static void mesh_library_remove_name(mesh_slot *m, const char *name) {
    int at = mesh_library_find(m, name);
    if (at < 0) {
        return;
    }
    free(m->library_names[at]);
    for (int i = at + 1; i < m->library_count; i++) {
        m->library_names[i - 1] = m->library_names[i];
    }
    m->library_count--;
}

/* per-surface material bindings (F4a): copy the MeshData snapshot */
static int mesh_bind_materials(mesh_slot *m, const efx_meshdata *md) {    m->materials = calloc((size_t)md->surface_count, sizeof(efx_material));
    m->has_material = calloc((size_t)md->surface_count, sizeof(uint8_t));
    if (!m->materials || !m->has_material) {
        return -1;
    }
    for (int i = 0; i < md->surface_count; i++) {
        efx_material_default(&m->materials[i]);
        if (md->surfaces[i].has_material) {
            m->materials[i] = md->surfaces[i].material;
            m->has_material[i] = 1;
        }
        material_retain_maps(&m->materials[i]);
    }
    return 0;
}

/* undo a partially built mesh slot and release its native object */
static void mesh_create_abort(mesh_slot *m, void *native) {
    mesh_materials_free(m);
    pending_free(&m->pending);
    if (native && R.sink && R.sink->destroy_mesh) {
        R.sink->destroy_mesh(R.sink->ud, native);
    }
    m->native = NULL;
    m->used = 0;
}

uint64_t efx_render_mesh_create(const efx_meshdata *md) {
    if (!md || md->surface_count < 1 ||
        md->surface_count > EFX_MESH_MAX_SURFACES) {
        return 0;
    }
    mesh_slot *m = mesh_slot_acquire();
    if (!m) {
        return 0;
    }
    uint32_t gen = m->gen + 1;
    mesh_pending pending = {0, NULL, NULL};
    void *native = NULL;
    if (pending_build(&pending, md) != EFX_RENDER_OK) {
        return 0;
    }
    int skinned = md->rig != NULL;
    float **posed = NULL;
    int *vert_count = NULL;
    uint32_t **joints = NULL;
    float **weights = NULL;
    if (skinned &&
        mesh_build_skin_state(md, &pending, &posed, &vert_count, &joints,
                              &weights) != 0) {
        pending_free(&pending);
        return 0;
    }
    /* without a sink the mesh is CPU-only: native stays NULL and the
       interleaved CPU copy is retained below (ADR 0052) */
    if (R.sink && R.sink->create_mesh) {
        native = R.sink->create_mesh(R.sink->ud, pending.surfs, pending.count);
        if (!native) {
            /* F12: the interleaved CPU bind copy is retained for every mesh
             * (not just skinned ones) so createStaticMesh can read its
             * triangles; it is freed with the mesh. */
            mesh_skin_state_free(md, posed, vert_count, joints, weights);
            pending_free(&pending);
            return 0;
        }
    }
    m->used = 1;
    m->alive = 1;
    m->gen = gen;
    m->surface_count = md->surface_count;
    m->native = native;
    m->pending = pending;
    memcpy(m->bmin, md->bounds_min, sizeof(m->bmin));
    memcpy(m->bmax, md->bounds_max, sizeof(m->bmax));
    m->skinned = skinned;
    m->posed = posed;
    m->vert_count = vert_count;
    m->joints = joints;
    m->weights = weights;
    m->pose_revision = 0;
    if (mesh_bind_materials(m, md) != 0) {
        mesh_create_abort(m, native);
        return 0;
    }
    /* F6c: deep-copy the rig payload so the Mesh outlives its MeshData */
    m->rig = efx_rig_clone(md->rig);
    if (md->rig && !m->rig) {
        mesh_create_abort(m, native);
        return 0;
    }
    if (m->rig) {
        if (m->rig->joint_count > 0) {
            m->joint_world = malloc((size_t)m->rig->joint_count * 16 *
                                    sizeof(float));
            if (!m->joint_world ||
                efx_skin_bind_world(m->rig, m->joint_world) != 0) {
                mesh_create_abort(m, native);
                return 0;
            }
        }
        if (mesh_library_add(m, "") != 0) {
            mesh_create_abort(m, native);
            return 0;
        }
    }
    uint32_t idx = (uint32_t)(m - R.meshes) + 1;
    if ((int)idx > R.mesh_count) {
        R.mesh_count = (int)idx;
    }
    return ((uint64_t)gen << 32) | (uint64_t)idx;
}

void mesh_materials_free(mesh_slot *m) {
    if (m->materials) {
        for (int i = 0; i < m->surface_count; i++) {
            material_release_maps(&m->materials[i]);
        }
    }
    free(m->materials);
    free(m->has_material);
    m->materials = NULL;
    m->has_material = NULL;
    if (m->posed) {
        for (int i = 0; i < m->surface_count; i++) {
            free(m->posed[i]);
        }
        free(m->posed);
        m->posed = NULL;
    }
    if (m->joints) {
        for (int i = 0; i < m->surface_count; i++) {
            free(m->joints[i]);
        }
        free(m->joints);
        m->joints = NULL;
    }
    if (m->weights) {
        for (int i = 0; i < m->surface_count; i++) {
            free(m->weights[i]);
        }
        free(m->weights);
        m->weights = NULL;
    }
    free(m->vert_count);
    m->vert_count = NULL;
    free(m->joint_world);
    m->joint_world = NULL;
    if (m->library_names) {
        for (int i = 0; i < m->library_count; i++) {
            free(m->library_names[i]);
        }
        free(m->library_names);
        m->library_names = NULL;
        m->library_count = 0;
    }
    efx_rig_free(m->rig);
    m->rig = NULL;
    pending_free(&m->pending);
}

static int mesh_release(uint64_t h, mesh_slot **out) {
    mesh_slot *m = mesh_get(h);
    if (!m) {
        return EFX_RENDER_ERR_HANDLE;
    }
    if (!m->alive) {
        return EFX_RENDER_OK; /* idempotent */
    }
    m->alive = 0;
    if (!m->native && m->pending.data) {
        /* upload never happened; release the slot right away */
        pending_free(&m->pending);
        mesh_materials_free(m);
        m->used = 0;
        return EFX_RENDER_OK;
    }
    /* deferred native release at frame end (resource lifecycle rules) */
    if (R.sink && R.sink->destroy_mesh) {
        if (R.deferred_mesh_count >= R.deferred_mesh_cap) {
            if (!pool_grow((void **)&R.deferred_mesh, &R.deferred_mesh_cap,
                           R.deferred_mesh_count + 1, sizeof(int), 16)) {
                return EFX_RENDER_ERR_NOMEM;
            }
        }
        R.deferred_mesh[R.deferred_mesh_count++] = (int)(m - R.meshes);
    }
    if (out) {
        *out = m;
    }
    return EFX_RENDER_OK;
}

int efx_render_mesh_destroy(uint64_t h) {
    return mesh_release(h, NULL);
}

int efx_render_mesh_alive(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    return m && m->alive;
}

int efx_render_mesh_surface_count(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    return m && m->alive ? m->surface_count : -1;
}

int efx_render_mesh_bounds(uint64_t h, float out_min[3], float out_max[3]) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive) {
        return 0;
    }
    if (out_min) {
        memcpy(out_min, m->bmin, sizeof(m->bmin));
    }
    if (out_max) {
        memcpy(out_max, m->bmax, sizeof(m->bmax));
    }
    return 1;
}

void *efx_render_mesh_native(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    return m ? m->native : NULL;
}

int efx_render_mesh_geometry_count(uint64_t h, int *out_verts,
                                   int *out_indices) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive) return 0;
    int verts = 0, indices = 0;
    for (int i = 0; i < m->pending.count; i++) {
        const efx_mesh_gpu_surface *s = &m->pending.surfs[i];
        verts += s->vertex_count;
        indices += s->indices ? s->index_count : s->vertex_count;
    }
    if (out_verts) *out_verts = verts;
    if (out_indices) *out_indices = indices;
    return 1;
}

int efx_render_mesh_geometry(uint64_t h, float *positions,
                             uint32_t *indices) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !positions || !indices) return 0;
    int vbase = 0;
    int ibase = 0;
    for (int i = 0; i < m->pending.count; i++) {
        const efx_mesh_gpu_surface *s = &m->pending.surfs[i];
        for (int v = 0; v < s->vertex_count; v++) {
            const float *src = &s->interleaved[(size_t)v * 14];
            positions[(size_t)(vbase + v) * 3 + 0] = src[0];
            positions[(size_t)(vbase + v) * 3 + 1] = src[1];
            positions[(size_t)(vbase + v) * 3 + 2] = src[2];
        }
        if (s->indices) {
            for (int k = 0; k < s->index_count; k++) {
                indices[ibase + k] = (uint32_t)(vbase + s->indices[k]);
            }
            ibase += s->index_count;
        } else {
            for (int v = 0; v < s->vertex_count; v++) {
                indices[ibase + v] = (uint32_t)(vbase + v);
            }
            ibase += s->vertex_count;
        }
        vbase += s->vertex_count;
    }
    return 1;
}

const efx_rig *efx_render_mesh_rig(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    return (m && m->alive) ? m->rig : NULL;
}

int efx_render_mesh_skinned(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    return m && m->alive && m->skinned;
}

/* F15: one clip deep copy for a slot rebuild. `library` is NULL for the
 * default slot. */
static void mesh_clip_free(efx_animation_clip *c) {
    if (!c) {
        return;
    }
    if (c->channels) {
        for (int j = 0; j < c->channel_count; j++) {
            free(c->channels[j].times);
            free(c->channels[j].values);
        }
        free(c->channels);
    }
    free(c->name);
    free(c->library);
    memset(c, 0, sizeof(*c));
}

static efx_animation_clip *mesh_clip_clone(const efx_animation_clip *src) {
    efx_animation_clip *dst = calloc(1, sizeof(*dst));
    if (!dst) {
        return NULL;
    }
    dst->name = clone_cstr(src->name);
    dst->library = clone_cstr(src->library);
    dst->channel_count = src->channel_count;
    if ((src->name && !dst->name) || (src->library && !dst->library)) {
        mesh_clip_free(dst);
        return NULL;
    }
    if (src->channel_count > 0) {
        dst->channels = calloc((size_t)src->channel_count,
                               sizeof(efx_anim_channel));
        if (!dst->channels) {
            mesh_clip_free(dst);
            return NULL;
        }
        for (int j = 0; j < src->channel_count; j++) {
            const efx_anim_channel *sc = &src->channels[j];
            efx_anim_channel *dc = &dst->channels[j];
            *dc = *sc;
            dc->times = clone_floats(sc->times, sc->times_len);
            dc->values = clone_floats(sc->values, sc->values_len);
            if ((sc->times_len && !dc->times) ||
                (sc->values_len && !dc->values)) {
                mesh_clip_free(dst);
                return NULL;
            }
        }
    }
    return dst;
}

static int rig_find_joint_name(const efx_rig *rig, const char *name) {
    if (!rig || !name || !name[0] || !rig->joint_names) {
        return -1;
    }
    for (int j = 0; j < rig->joint_count; j++) {
        if (rig->joint_names[j] && strcmp(rig->joint_names[j], name) == 0) {
            return j;
        }
    }
    return -1;
}

/* copy one skeleton-free library clip into mesh clip space, resolving each
 * target name to the mesh joint (unmatched channels are dropped) */
static efx_animation_clip *mesh_clip_from_library(const efx_rig *rig,
                                                  const efx_anim_lib_clip *src,
                                                  const char *library) {
    efx_animation_clip *dst = calloc(1, sizeof(*dst));
    if (!dst) {
        return NULL;
    }
    dst->name = clone_cstr(src->name);
    dst->library = library && library[0] ? clone_cstr(library) : NULL;
    if (!dst->name || (library && library[0] && !dst->library)) {
        mesh_clip_free(dst);
        return NULL;
    }
    if (src->channel_count > 0) {
        dst->channels = calloc((size_t)src->channel_count,
                               sizeof(efx_anim_channel));
        if (!dst->channels) {
            mesh_clip_free(dst);
            return NULL;
        }
    }
    int n = 0;
    for (int j = 0; j < src->channel_count; j++) {
        const efx_anim_lib_channel *sc = &src->channels[j];
        int joint = rig_find_joint_name(rig, sc->target_name);
        if (joint < 0) {
            continue;
        }
        efx_anim_channel *dc = &dst->channels[n++];
        dc->target_node = rig->joint_nodes[joint];
        dc->path = sc->path;
        dc->interpolation = sc->interpolation;
        dc->components = sc->components;
        dc->times_len = sc->times_len;
        dc->values_len = sc->values_len;
        dc->times = clone_floats(sc->times, sc->times_len);
        dc->values = clone_floats(sc->values, sc->values_len);
        if ((sc->times_len && !dc->times) ||
            (sc->values_len && !dc->values)) {
            mesh_clip_free(dst);
            return NULL;
        }
    }
    dst->channel_count = n;
    return dst;
}

int efx_render_mesh_set_animation_library(uint64_t h,
                                          const efx_animation_library *lib,
                                          const char *name) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig) {
        return EFX_RENDER_ERR_HANDLE;
    }
    if (!lib || !name || strchr(name, '/')) {
        return EFX_RENDER_ERR_ARG;
    }
    int keep = 0;
    for (int i = 0; i < m->rig->clip_count; i++) {
        const efx_animation_clip *c = &m->rig->clips[i];
        int same = name[0] ? (c->library && strcmp(c->library, name) == 0)
                           : (c->library == NULL || c->library[0] == '\0');
        if (!same) {
            keep++;
        }
    }
    int total = keep + lib->clip_count;
    efx_animation_clip *next = total > 0 ?
        calloc((size_t)total, sizeof(efx_animation_clip)) : NULL;
    if (total > 0 && !next) {
        return EFX_RENDER_ERR_NOMEM;
    }
    int n = 0;
    /* default clips first, then the surviving named clips, then the new
     * named slot; numeric default indices therefore stay 0..default-1 */
    if (!name[0]) {
        for (int i = 0; i < lib->clip_count; i++) {
            efx_animation_clip *c = mesh_clip_from_library(
                m->rig, &lib->clips[i], name);
            if (!c) {
                for (int k = 0; k < n; k++) mesh_clip_free(&next[k]);
                free(next);
                return EFX_RENDER_ERR_NOMEM;
            }
            next[n++] = *c;
            free(c);
        }
    }
    for (int i = 0; i < m->rig->clip_count; i++) {
        const efx_animation_clip *c = &m->rig->clips[i];
        int same = name[0] ? (c->library && strcmp(c->library, name) == 0)
                           : (c->library == NULL || c->library[0] == '\0');
        if (same) {
            continue;
        }
        efx_animation_clip *copy = mesh_clip_clone(c);
        if (!copy) {
            for (int k = 0; k < n; k++) mesh_clip_free(&next[k]);
            free(next);
            return EFX_RENDER_ERR_NOMEM;
        }
        next[n++] = *copy;
        free(copy);
    }
    if (name[0]) {
        for (int i = 0; i < lib->clip_count; i++) {
            efx_animation_clip *c = mesh_clip_from_library(
                m->rig, &lib->clips[i], name);
            if (!c) {
                for (int k = 0; k < n; k++) mesh_clip_free(&next[k]);
                free(next);
                return EFX_RENDER_ERR_NOMEM;
            }
            next[n++] = *c;
            free(c);
        }
    }
    /* slot existence (including an empty library) is tracked separately */
    if (mesh_library_add(m, name) != 0) {
        for (int k = 0; k < n; k++) mesh_clip_free(&next[k]);
        free(next);
        return EFX_RENDER_ERR_NOMEM;
    }
    for (int i = 0; i < m->rig->clip_count; i++) {
        mesh_clip_free(&m->rig->clips[i]);
    }
    free(m->rig->clips);
    m->rig->clips = next;
    m->rig->clip_count = n;
    return EFX_RENDER_OK;
}

int efx_render_mesh_remove_animation_library(uint64_t h, const char *name) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig || !name) {
        return EFX_RENDER_ERR_HANDLE;
    }
    int keep = 0;
    for (int i = 0; i < m->rig->clip_count; i++) {
        const efx_animation_clip *c = &m->rig->clips[i];
        int same = name[0] ? (c->library && strcmp(c->library, name) == 0)
                           : (c->library == NULL || c->library[0] == '\0');
        if (!same) {
            keep++;
        }
    }
    efx_animation_clip *next = keep > 0 ?
        calloc((size_t)keep, sizeof(efx_animation_clip)) : NULL;
    if (keep > 0 && !next) {
        return EFX_RENDER_ERR_NOMEM;
    }
    int n = 0;
    for (int i = 0; i < m->rig->clip_count; i++) {
        const efx_animation_clip *c = &m->rig->clips[i];
        int same = name[0] ? (c->library && strcmp(c->library, name) == 0)
                           : (c->library == NULL || c->library[0] == '\0');
        if (same) {
            continue;
        }
        efx_animation_clip *copy = mesh_clip_clone(c);
        if (!copy) {
            for (int k = 0; k < n; k++) mesh_clip_free(&next[k]);
            free(next);
            return EFX_RENDER_ERR_NOMEM;
        }
        next[n++] = *copy;
        free(copy);
    }
    for (int i = 0; i < m->rig->clip_count; i++) {
        mesh_clip_free(&m->rig->clips[i]);
    }
    free(m->rig->clips);
    m->rig->clips = next;
    m->rig->clip_count = n;
    mesh_library_remove_name(m, name);
    return EFX_RENDER_OK;
}

int efx_render_mesh_default_clip_count(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig) {
        return -1;
    }
    int n = 0;
    for (int i = 0; i < m->rig->clip_count; i++) {
        if (!m->rig->clips[i].library || !m->rig->clips[i].library[0]) {
            n++;
        }
    }
    return n;
}

int efx_render_mesh_default_clip_at(uint64_t h, int index) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig || index < 0) {
        return -1;
    }
    int n = 0;
    for (int i = 0; i < m->rig->clip_count; i++) {
        if (!m->rig->clips[i].library || !m->rig->clips[i].library[0]) {
            if (n == index) {
                return i;
            }
            n++;
        }
    }
    return -1;
}

int efx_render_mesh_resolve_clip(uint64_t h, const char *identifier) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig || !identifier) {
        return -1;
    }
    /* exact default name first (keeps default clip names containing '/' usable) */
    for (int i = 0; i < m->rig->clip_count; i++) {
        const efx_animation_clip *c = &m->rig->clips[i];
        if ((!c->library || !c->library[0]) && c->name &&
            strcmp(c->name, identifier) == 0) {
            return i;
        }
    }
    const char *slash = strchr(identifier, '/');
    if (!slash || slash == identifier) {
        return -1;
    }
    size_t slot_len = (size_t)(slash - identifier);
    const char *clip_name = slash + 1;
    for (int i = 0; i < m->rig->clip_count; i++) {
        const efx_animation_clip *c = &m->rig->clips[i];
        if (c->library && strlen(c->library) == slot_len &&
            strncmp(c->library, identifier, slot_len) == 0 && c->name &&
            strcmp(c->name, clip_name) == 0) {
            return i;
        }
    }
    return -1;
}

int efx_render_mesh_library_count(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    return (m && m->alive) ? m->library_count : -1;
}

const char *efx_render_mesh_library_name(uint64_t h, int index) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || index < 0 || index >= m->library_count) {
        return NULL;
    }
    return m->library_names[index];
}

int efx_render_mesh_joint_count(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive) {
        return -1;
    }
    return m->rig ? m->rig->joint_count : 0;
}

const char *efx_render_mesh_joint_name(uint64_t h, int joint) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig || !m->rig->joint_names ||
        joint < 0 || joint >= m->rig->joint_count) {
        return NULL;
    }
    return m->rig->joint_names[joint];
}

int efx_render_mesh_find_joint(uint64_t h, const char *name) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig) {
        return -1;
    }
    return rig_find_joint_name(m->rig, name);
}

static void mesh_mat_mul(float out[16], const float a[16], const float b[16]) {
    float r[16];
    for (int c = 0; c < 4; c++) {
        for (int row = 0; row < 4; row++) {
            float v = 0.0f;
            for (int k = 0; k < 4; k++) {
                v += a[k * 4 + row] * b[c * 4 + k];
            }
            r[c * 4 + row] = v;
        }
    }
    memcpy(out, r, sizeof(r));
}

int efx_render_mesh_joint_matrix(uint64_t h, int joint, float out[16]) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig || !m->joint_world || !out) {
        return EFX_RENDER_ERR_HANDLE;
    }
    if (joint < 0 || joint >= m->rig->joint_count) {
        return EFX_RENDER_ERR_INDEX;
    }
    memcpy(out, m->joint_world + (size_t)joint * 16, 16 * sizeof(float));
    return EFX_RENDER_OK;
}

int efx_render_mesh_skin_matrix(uint64_t h, int joint, float out[16]) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig || !m->joint_world || !out) {
        return EFX_RENDER_ERR_HANDLE;
    }
    if (joint < 0 || joint >= m->rig->joint_count) {
        return EFX_RENDER_ERR_INDEX;
    }
    mesh_mat_mul(out, m->joint_world + (size_t)joint * 16,
                 m->rig->inverse_bind + (size_t)joint * 16);
    return EFX_RENDER_OK;
}

int efx_render_mesh_find_clip(uint64_t h, const char *name) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->rig || !name) {
        return -1;
    }
    for (int i = 0; i < m->rig->clip_count; i++) {
        const efx_animation_clip *c = &m->rig->clips[i];
        if ((!c->library || !c->library[0]) && c->name &&
            strcmp(c->name, name) == 0) {
            return i;
        }
    }
    return -1;
}

int efx_render_mesh_pose(uint64_t h, const efx_pose_sample *samples,
                         int count) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->skinned || !m->rig) {
        return EFX_RENDER_ERR_HANDLE;
    }
    if (count < 0 || (count > 0 && !samples)) {
        return EFX_RENDER_ERR_INDEX;
    }
    for (int i = 0; i < count; i++) {
        if (samples[i].clip < 0 || samples[i].clip >= m->rig->clip_count) {
            return EFX_RENDER_ERR_INDEX;
        }
    }
    int joints = m->rig->joint_count;
    if (joints <= 0) {
        return EFX_RENDER_OK; /* no usable joint transform: bind pose */
    }
    float *palette = malloc((size_t)joints * 16 * sizeof(float));
    if (!palette) {
        return EFX_RENDER_ERR_NOMEM;
    }
    if (efx_skin_evaluate_world(m->rig, samples, count, palette,
                                m->joint_world) != 0) {
        free(palette);
        return EFX_RENDER_ERR_INDEX;
    }
    for (int i = 0; i < m->surface_count; i++) {
        if (!m->posed || !m->posed[i] || !m->joints || !m->joints[i] ||
            !m->weights || !m->weights[i] || !m->pending.surfs) {
            continue;
        }
        const float *bind = m->pending.surfs[i].interleaved;
        efx_skin_surface(bind, m->vert_count[i], m->joints[i], m->weights[i],
                         palette, joints, m->posed[i]);
    }
    free(palette);
    m->pose_revision++;
    return EFX_RENDER_OK;
}

const float *efx_render_mesh_posed(uint64_t h, int surface) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive || !m->posed || surface < 0 ||
        surface >= m->surface_count) {
        return NULL;
    }
    return m->posed[surface];
}

uint32_t efx_render_mesh_pose_revision(uint64_t h) {
    mesh_slot *m = mesh_get(h);
    return (m && m->alive) ? m->pose_revision : 0;
}

int efx_render_mesh_set_material(uint64_t h, int surface,
                                 const efx_material *mat, int has) {
    mesh_slot *m = mesh_get(h);
    if (!m || !m->alive) {
        return EFX_RENDER_ERR_HANDLE;
    }
    if (surface < 0 || surface >= m->surface_count) {
        return EFX_RENDER_ERR_INDEX;
    }
    material_release_maps(&m->materials[surface]);
    if (has && mat) {
        m->materials[surface] = *mat;
        m->has_material[surface] = 1;
        material_retain_maps(&m->materials[surface]);
    } else {
        efx_material_default(&m->materials[surface]);
        m->has_material[surface] = 0;
    }
    return EFX_RENDER_OK;
}

int efx_render_mesh_surface_material(uint64_t h, int surface,
                                     efx_material *out) {
    /* no alive check: playback may still reference a mesh destroyed earlier
     * in the same frame (native and materials release at frame end) */
    mesh_slot *m = mesh_get(h);
    if (!m || surface < 0 || surface >= m->surface_count) {
        if (out) {
            efx_material_default(out);
        }
        return -1;
    }
    if (out) {
        *out = m->materials[surface];
    }
    return m->has_material[surface] ? 1 : 0;
}

/* -------------------------------------------------------------- affine */
static float lclampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static void lnormalize3(float out[3], const float v[3]) {
    float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len > 0.0f) {
        out[0] = v[0] / len;
        out[1] = v[1] / len;
        out[2] = v[2] / len;
    } else {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
    }
}

/* toon diffuse transfer (add-toon-shading): mirrors the shader's
 * efx_toon_ramp; disabled returns the original N·L factor exactly */
static float toon_ramp(const efx_material *mat, float x) {
    if (!mat->toon_enabled) {
        return x;
    }
    if (x <= 0.0f) {
        return 0.0f;
    }
    float e0 = lclampf(mat->toon_threshold - mat->toon_softness, 0.0f, 1.0f);
    float e1 = lclampf(mat->toon_threshold + mat->toon_softness, 0.0f, 1.0f);
    if (e1 <= e0) {
        return x >= mat->toon_threshold ? 1.0f : 0.0f;
    }
    float t = lclampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/* one light's contribution (shares the exact formula with the shader;
 * channel maps scale the diffuse/specular colors, ADR 0026/0027) */
static void lighting_term(const efx_material *mat, const efx_map_samples *maps,
                          const float contrib[3], float atten, const float N[3],
                          const float V[3], const float L[3],
                          const float albedo[3], float out[3]) {
    float ndl = N[0] * L[0] + N[1] * L[1] + N[2] * L[2];
    if (ndl < 0.0f) {
        ndl = 0.0f;
    }
    ndl = toon_ramp(mat, ndl);
    float H[3] = {L[0] + V[0], L[1] + V[1], L[2] + V[2]};
    float Hn[3];
    lnormalize3(Hn, H);
    float ndh = N[0] * Hn[0] + N[1] * Hn[1] + N[2] * Hn[2];
    if (ndh < 0.0f) {
        ndh = 0.0f;
    }
    float sp = powf(ndh, mat->shininess);
    float scale = atten;
    for (int c = 0; c < 3; c++) {
        float dc = mat->diffuse[c] * maps->diffuse[c];
        float sc = mat->specular[c] * maps->specular[c];
        float d = dc * albedo[c] * ndl;
        float s = sc * sp;
        out[c] += (d + s) * contrib[c] * scale;
    }
}

int efx_lighting_shade(const efx_material *mat, const efx_light_set *lights,
                       const float world_pos[3], const float normal[3],
                       const float camera_pos[3], const float albedo[4],
                       const efx_map_samples *maps, float shadow,
                       float out[4]) {
    efx_material def;
    efx_light_set empty;
    efx_map_samples neutral;
    if (!mat) {
        efx_material_default(&def);
        mat = &def;
    }
    if (!lights) {
        memset(&empty, 0, sizeof(empty));
        lights = &empty;
    }
    if (!maps) {
        for (int c = 0; c < 3; c++) {
            neutral.ambient[c] = 1.0f;
            neutral.diffuse[c] = 1.0f;
            neutral.specular[c] = 1.0f;
            neutral.emissive[c] = 1.0f;
        }
        neutral.mask_alpha = 1.0f;
        neutral.has_mask = 0;
        maps = &neutral;
    }
    if (mat->alpha_mode != EFX_ALPHA_BLEND && maps->has_mask &&
        maps->mask_alpha < 0.5f) {
        return 1; /* alpha-mask cutout (ADR 0027); never in blend mode */
    }
    /* alpha-mode output alpha (material-alpha-modes): opaque/mask saturate
       to 1; blend honors diffuse.a × albedo.a (albedo = vertex × tint) */
    float out_a = mat->alpha_mode == EFX_ALPHA_BLEND
                      ? lclampf(mat->diffuse[3] * albedo[3], 0.0f, 1.0f)
                      : 1.0f;
    if (mat->unlit) {
        /* unlit bypass: diffuse color × map × albedo, no light contribution
           (mirrors the shader's mat_params.y branch) */
        for (int c = 0; c < 3; c++) {
            out[c] = lclampf(mat->diffuse[c] * maps->diffuse[c] * albedo[c],
                             0.0f, 1.0f);
        }
        out[3] = out_a;
        return 0;
    }
    float N[3];
    lnormalize3(N, normal);
    float V[3] = {camera_pos[0] - world_pos[0],
                  camera_pos[1] - world_pos[1],
                  camera_pos[2] - world_pos[2]};
    lnormalize3(V, V);

    const float *ambient =
        mat->has_ambient_color ? mat->ambient : lights->ambient;
    float strength = mat->ambient_map_strength;
    if (!(strength >= 0.0f)) {
        strength = 0.0f;
    } else if (strength > 1.0f) {
        strength = 1.0f;
    }
    float col[3];
    for (int c = 0; c < 3; c++) {
        float m_amb = 1.0f + strength * (maps->ambient[c] - 1.0f);
        col[c] = ambient[c] * m_amb * albedo[c] +
                 mat->emissive[c] * maps->emissive[c];
    }
    for (int i = 0; i < EFX_MAX_POINT_LIGHTS; i++) {
        const efx_point_light *p = &lights->points[i];
        if (!p->enabled) {
            continue;
        }
        float toL[3] = {p->pos[0] - world_pos[0],
                        p->pos[1] - world_pos[1],
                        p->pos[2] - world_pos[2]};
        float d = sqrtf(toL[0] * toL[0] + toL[1] * toL[1] + toL[2] * toL[2]);
        float L[3];
        if (d > 0.0f) {
            L[0] = toL[0] / d;
            L[1] = toL[1] / d;
            L[2] = toL[2] / d;
        } else {
            L[0] = 0.0f; L[1] = 1.0f; L[2] = 0.0f;
        }
        float atten = p->range > 0.0f ? lclampf(1.0f - d / p->range, 0.0f, 1.0f)
                                      : 1.0f;
        lighting_term(mat, maps, p->color, atten, N, V, L, albedo, col);
    }
    if (lights->directional.enabled) {
        const efx_dir_light *dl = &lights->directional;
        float L[3] = {-dl->dir[0], -dl->dir[1], -dl->dir[2]};
        lnormalize3(L, L);
        float s = lclampf(shadow, 0.0f, 1.0f);
        float contrib[3] = {dl->color[0] * s, dl->color[1] * s,
                            dl->color[2] * s};
        lighting_term(mat, maps, contrib, 1.0f, N, V, L, albedo, col);
    }
    out[0] = lclampf(col[0], 0.0f, 1.0f);
    out[1] = lclampf(col[1], 0.0f, 1.0f);
    out[2] = lclampf(col[2], 0.0f, 1.0f);
    out[3] = out_a;
    return 0;
}

/* fog factor for a view distance (shares the exact formulas with the mesh
 * shader): linear near/far ramp clamped to [0,1], exp, exp2 */
static float fog_factor(const efx_fog *fog, float d) {
    if (fog->mode == EFX_FOG_LINEAR) {
        float span = fog->far_z - fog->near_z;
        if (!(span > 0.0f)) {
            return d >= fog->far_z ? 1.0f : 0.0f;
        }
        return lclampf((d - fog->near_z) / span, 0.0f, 1.0f);
    }
    if (fog->mode == EFX_FOG_EXP2) {
        float k = fog->density * d;
        return 1.0f - expf(-k * k);
    }
    return 1.0f - expf(-fog->density * d); /* EFX_FOG_EXP */
}

void efx_fog_apply(const efx_fog *fog, float view_distance, float color[4]) {
    if (!fog || !fog->enabled) {
        return;
    }
    float f = fog_factor(fog, view_distance);
    for (int c = 0; c < 3; c++) {
        color[c] = color[c] + (fog->color[c] - color[c]) * f;
    }
}
