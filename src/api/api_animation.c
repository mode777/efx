#include "api/api_internal.h"

/* F15 — explicit glTF document, external animation libraries, rig queries. */

static int doc_alive(const efxjs_gltfdocument *d) {
    return d && d->alive && efx_gltf_document_alive(d->doc);
}

static int lib_alive(const efxjs_animationlibrary *l) {
    return l && l->alive && l->lib;
}

efxjs_gltfdocument *efx_api_get_live_gltfdocument(JSContext *ctx,
                                                  JSValueConst v) {
    efxjs_gltfdocument *d = JS_GetOpaque2(ctx, v, gltfdocument_class_id);
    if (!d) {
        efx_api_type_error(ctx, "expected a GltfDocument");
        return NULL;
    }
    if (!doc_alive(d)) {
        efx_api_type_error(ctx, "using a destroyed resource");
        return NULL;
    }
    return d;
}

efxjs_animationlibrary *efx_api_get_live_animationlibrary(JSContext *ctx,
                                                           JSValueConst v) {
    efxjs_animationlibrary *l =
        JS_GetOpaque2(ctx, v, animationlibrary_class_id);
    if (!l) {
        efx_api_type_error(ctx, "expected an AnimationLibrary");
        return NULL;
    }
    if (!lib_alive(l)) {
        efx_api_type_error(ctx, "using a destroyed resource");
        return NULL;
    }
    return l;
}

/* map a glTF error to the canonical script-facing message (the web prelude
 * uses the same table) */
static JSValue gltf_error(JSContext *ctx, int err) {
    switch (err) {
    case EFX_GLTF_ERR_UNSUPPORTED:
        return efx_api_plain_error(
            ctx, "glTF asset requires an unsupported extension");
    case EFX_GLTF_ERR_SELECTION:
        return efx_api_plain_error(ctx, "glTF mesh selection matched no mesh");
    case EFX_GLTF_ERR_CAP:
        return efx_api_plain_error(
            ctx, "glTF mesh exceeds the surface count limit");
    case EFX_GLTF_ERR_IMAGE:
        return efx_api_plain_error(ctx, "glTF image decode failed");
    case EFX_GLTF_ERR_NOMEM:
        return efx_api_generic_error(ctx, "out of memory");
    case EFX_GLTF_ERR_IO:
        return efx_api_plain_error(ctx, "glTF resource could not be read");
    default:
        return efx_api_plain_error(ctx, "invalid or malformed glTF asset");
    }
}

static JSValue wrap_gltf_document(JSContext *ctx, efx_gltf_document *doc) {
    if (!doc) {
        return efx_api_generic_error(ctx, "out of memory");
    }
    efxjs_gltfdocument *d = calloc(1, sizeof(*d));
    if (!d) {
        efx_gltf_document_destroy(doc);
        return efx_api_generic_error(ctx, "out of memory");
    }
    d->doc = doc;
    d->alive = 1;
    JSValue obj = JS_NewObjectClass(ctx, gltfdocument_class_id);
    JS_SetOpaque(obj, d);
    return obj;
}

static JSValue wrap_animation_library(JSContext *ctx,
                                      efx_animation_library *lib) {
    if (!lib) {
        return efx_api_generic_error(ctx, "out of memory");
    }
    efxjs_animationlibrary *l = calloc(1, sizeof(*l));
    if (!l) {
        efx_animation_library_free(lib);
        return efx_api_generic_error(ctx, "out of memory");
    }
    l->lib = lib;
    l->alive = 1;
    JSValue obj = JS_NewObjectClass(ctx, animationlibrary_class_id);
    JS_SetOpaque(obj, l);
    return obj;
}

/* prelude natives: return a wrapper or the negated engine error code */
JSValue efx_js_load_gltf_wire(JSContext *ctx, JSValueConst this_val,
                              int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 1 || !JS_IsString(argv[0])) {
        return efx_api_type_error(ctx, "loadGltf requires a path string");
    }
    struct efx_host_state *h = efx_api_host_state(ctx);
    if (!h->resource) {
        return JS_NewInt32(ctx, -EFX_GLTF_ERR_IO);
    }
    const char *path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }
    int err = EFX_GLTF_OK;
    efx_gltf_document *doc =
        efx_gltf_document_open(h->resource, path, &err);
    JS_FreeCString(ctx, path);
    if (!doc) {
        return JS_NewInt32(ctx, -err);
    }
    return wrap_gltf_document(ctx, doc);
}

JSValue efx_js_load_animation_library_wire(JSContext *ctx,
                                           JSValueConst this_val, int argc,
                                           JSValueConst *argv) {
    (void)this_val;
    if (argc < 1 || !JS_IsString(argv[0])) {
        return efx_api_type_error(ctx,
                                  "loadAnimationLibrary requires a path string");
    }
    struct efx_host_state *h = efx_api_host_state(ctx);
    if (!h->resource) {
        return JS_NewInt32(ctx, -EFX_GLTF_ERR_IO);
    }
    const char *path = JS_ToCString(ctx, argv[0]);
    if (!path) {
        return JS_EXCEPTION;
    }
    int err = EFX_GLTF_OK;
    efx_animation_library *lib =
        efx_gltf_load_animation_library(h->resource, path, &err);
    JS_FreeCString(ctx, path);
    if (!lib) {
        return JS_NewInt32(ctx, -err);
    }
    return wrap_animation_library(ctx, lib);
}

/* ------------------------------------------------------- GltfDocument */

static JSValue doc_name_list(JSContext *ctx, JSValueConst this_val,
                             int animations) {
    efxjs_gltfdocument *d = efx_api_get_live_gltfdocument(ctx, this_val);
    if (!d) {
        return JS_EXCEPTION;
    }
    int n = animations ? efx_gltf_document_animation_count(d->doc)
                       : efx_gltf_document_mesh_count(d->doc);
    if (n < 0) {
        return efx_api_type_error(ctx, "using a destroyed resource");
    }
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < n; i++) {
        const char *name = animations
            ? efx_gltf_document_animation_name(d->doc, i)
            : efx_gltf_document_mesh_name(d->doc, i);
        JS_SetPropertyUint32(ctx, arr, (uint32_t)i,
                             JS_NewString(ctx, name ? name : ""));
    }
    return arr;
}

static JSValue efx_js_doc_getMeshNames(JSContext *ctx, JSValueConst this_val) {
    return doc_name_list(ctx, this_val, 0);
}

static JSValue efx_js_doc_getAnimationNames(JSContext *ctx,
                                            JSValueConst this_val) {
    return doc_name_list(ctx, this_val, 1);
}

static int read_doc_mesh_opts(JSContext *ctx, JSValueConst opts,
                              efx_gltf_mesh_opts *out, char **out_name) {
    memset(out, 0, sizeof(*out));
    *out_name = NULL;
    if (JS_IsUndefined(opts) || JS_IsNull(opts)) {
        return 0;
    }
    if (!JS_IsObject(opts)) {
        efx_api_type_error(ctx, "createMeshData options must be an object");
        return -1;
    }
    static const char *known[] = {"mesh"};
    if (efx_api_check_known_fields(ctx, opts, known, 1,
                                   "createMeshData") != 0) {
        return -1;
    }
    JSValue mv = JS_GetPropertyStr(ctx, opts, "mesh");
    if (JS_IsUndefined(mv)) {
        JS_FreeValue(ctx, mv);
        return 0;
    }
    out->has_mesh = 1;
    if (JS_IsString(mv)) {
        const char *name = JS_ToCString(ctx, mv);
        if (!name) {
            JS_FreeValue(ctx, mv);
            return -1;
        }
        *out_name = (char *)name;
        out->is_name = 1;
        out->mesh_name = name;
        JS_FreeValue(ctx, mv);
        return 0;
    }
    if (JS_IsNumber(mv)) {
        double d = 0;
        JS_ToFloat64(ctx, &d, mv);
        JS_FreeValue(ctx, mv);
        if (!isfinite(d) || d != floor(d) || d < 0) {
            efx_api_type_error(
                ctx, "mesh must be a non-negative integer or a name");
            return -1;
        }
        out->mesh_index = (int)d;
        return 0;
    }
    JS_FreeValue(ctx, mv);
    efx_api_type_error(ctx, "mesh must be a non-negative integer or a name");
    return -1;
}

static JSValue efx_js_doc_createMeshData(JSContext *ctx,
                                         JSValueConst this_val, int argc,
                                         JSValueConst *argv) {
    efxjs_gltfdocument *d = efx_api_get_live_gltfdocument(ctx, this_val);
    if (!d) {
        return JS_EXCEPTION;
    }
    efx_gltf_mesh_opts opts;
    char *name = NULL;
    if (read_doc_mesh_opts(ctx, argc >= 1 ? argv[0] : JS_UNDEFINED, &opts,
                           &name) != 0) {
        return JS_EXCEPTION;
    }
    int err = EFX_GLTF_OK;
    efx_meshdata *md = efx_gltf_document_meshdata(d->doc, &opts, &err);
    if (name) {
        JS_FreeCString(ctx, name);
    }
    if (!md) {
        return gltf_error(ctx, err);
    }
    efxjs_meshdata *wrap = calloc(1, sizeof(*wrap));
    if (!wrap) {
        efx_meshdata_destroy(md);
        return efx_api_generic_error(ctx, "out of memory");
    }
    wrap->md = md;
    wrap->alive = 1;
    JSValue obj = JS_NewObjectClass(ctx, meshdata_class_id);
    JS_SetOpaque(obj, wrap);
    return obj;
}

static JSValue efx_js_doc_createAnimationLibrary(JSContext *ctx,
                                                 JSValueConst this_val,
                                                 int argc,
                                                 JSValueConst *argv) {
    (void)argc;
    (void)argv;
    efxjs_gltfdocument *d = efx_api_get_live_gltfdocument(ctx, this_val);
    if (!d) {
        return JS_EXCEPTION;
    }
    int err = EFX_GLTF_OK;
    efx_animation_library *lib =
        efx_gltf_document_animation_library(d->doc, &err);
    if (!lib) {
        return gltf_error(ctx, err);
    }
    return wrap_animation_library(ctx, lib);
}

JSValue efx_api_gltfdocument_destroy(JSContext *ctx, void *p) {
    (void)ctx;
    efxjs_gltfdocument *d = (efxjs_gltfdocument *)p;
    if (d->alive) {
        d->alive = 0;
        efx_gltf_document_destroy(d->doc);
        d->doc = NULL;
    }
    return JS_UNDEFINED;
}

void efx_api_gltfdocument_release(void *p) {
    efxjs_gltfdocument *d = (efxjs_gltfdocument *)p;
    if (d->alive) {
        d->alive = 0;
        efx_gltf_document_destroy(d->doc);
        d->doc = NULL;
    }
}

const JSCFunctionListEntry
    gltfdocument_proto_funcs[GLTF_DOCUMENT_PROTO_COUNT] = {
    JS_CGETSET_DEF("meshNames", efx_js_doc_getMeshNames, NULL),
    JS_CGETSET_DEF("animationNames", efx_js_doc_getAnimationNames, NULL),
    JS_CFUNC_DEF("createMeshData", 0, efx_js_doc_createMeshData),
    JS_CFUNC_DEF("createAnimationLibrary", 0,
                 efx_js_doc_createAnimationLibrary),
};

/* ---------------------------------------------------- AnimationLibrary */

static JSValue efx_js_lib_getClipNames(JSContext *ctx, JSValueConst this_val) {
    efxjs_animationlibrary *l =
        efx_api_get_live_animationlibrary(ctx, this_val);
    if (!l) {
        return JS_EXCEPTION;
    }
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < l->lib->clip_count; i++) {
        JS_SetPropertyUint32(ctx, arr, (uint32_t)i,
                             JS_NewString(ctx, l->lib->clips[i].name ?
                                               l->lib->clips[i].name : ""));
    }
    return arr;
}

static JSValue efx_js_lib_getClipInfo(JSContext *ctx,
                                      JSValueConst this_val) {
    efxjs_animationlibrary *l =
        efx_api_get_live_animationlibrary(ctx, this_val);
    if (!l) {
        return JS_EXCEPTION;
    }
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < l->lib->clip_count; i++) {
        JSValue info = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, info, "name",
                          JS_NewString(ctx, l->lib->clips[i].name ?
                                             l->lib->clips[i].name : ""));
        JS_SetPropertyStr(ctx, info, "duration",
                          JS_NewFloat64(ctx,
                                        (double)efx_animation_library_clip_duration(
                                            l->lib, i)));
        JS_SetPropertyStr(ctx, info, "trackCount",
                          JS_NewInt32(ctx, l->lib->clips[i].channel_count));
        JS_SetPropertyUint32(ctx, arr, (uint32_t)i, info);
    }
    return arr;
}

JSValue efx_api_animationlibrary_destroy(JSContext *ctx, void *p) {
    (void)ctx;
    efxjs_animationlibrary *l = (efxjs_animationlibrary *)p;
    if (l->alive) {
        l->alive = 0;
        efx_animation_library_free(l->lib);
        l->lib = NULL;
    }
    return JS_UNDEFINED;
}

void efx_api_animationlibrary_release(void *p) {
    efxjs_animationlibrary *l = (efxjs_animationlibrary *)p;
    if (l->alive) {
        l->alive = 0;
        efx_animation_library_free(l->lib);
        l->lib = NULL;
    }
}

const JSCFunctionListEntry
    animationlibrary_proto_funcs[ANIMATION_LIBRARY_PROTO_COUNT] = {
    JS_CGETSET_DEF("clipNames", efx_js_lib_getClipNames, NULL),
    JS_CGETSET_DEF("clipInfo", efx_js_lib_getClipInfo, NULL),
};

/* --------------------------------------------------------- Mesh slots */

static int read_library_name(JSContext *ctx, JSValueConst v, const char **out,
                             const char *missing_msg, int *allocated) {
    *allocated = 0;
    if (JS_IsUndefined(v) || JS_IsNull(v)) {
        *out = "";
        return 0;
    }
    if (!JS_IsString(v)) {
        efx_api_type_error(ctx, missing_msg);
        return -1;
    }
    const char *s = JS_ToCString(ctx, v);
    if (!s) {
        return -1;
    }
    *allocated = 1;
    if (strchr(s, '/')) {
        JS_FreeCString(ctx, s);
        efx_api_type_error(ctx, "library name must not contain '/'");
        return -1;
    }
    *out = s;
    return 0;
}

JSValue efx_js_mesh_setAnimationLibrary(JSContext *ctx,
                                        JSValueConst this_val, int argc,
                                        JSValueConst *argv) {
    efxjs_mesh *m = efx_api_get_live_mesh(ctx, this_val);
    if (!m) {
        return JS_EXCEPTION;
    }
    if (argc < 1) {
        return efx_api_type_error(ctx,
                                  "setAnimationLibrary requires a library");
    }
    efxjs_animationlibrary *l =
        efx_api_get_live_animationlibrary(ctx, argv[0]);
    if (!l) {
        return JS_EXCEPTION;
    }
    const char *name = "";
    int name_owned = 0;
    if (read_library_name(ctx, argc >= 2 ? argv[1] : JS_UNDEFINED, &name,
                          "library name must be a string", &name_owned) != 0) {
        return JS_EXCEPTION;
    }
    int rc = efx_render_mesh_set_animation_library(m->handle, l->lib, name);
    if (name_owned) {
        JS_FreeCString(ctx, name);
    }
    if (rc == EFX_RENDER_ERR_HANDLE) {
        return efx_api_type_error(ctx,
                                  "setAnimationLibrary requires a Mesh with a rig");
    }
    if (rc == EFX_RENDER_ERR_ARG) {
        return efx_api_type_error(ctx, "invalid animation library slot");
    }
    if (rc == EFX_RENDER_ERR_NOMEM) {
        return efx_api_generic_error(ctx, "out of memory");
    }
    return JS_UNDEFINED;
}

JSValue efx_js_mesh_removeAnimationLibrary(JSContext *ctx,
                                           JSValueConst this_val, int argc,
                                           JSValueConst *argv) {
    efxjs_mesh *m = efx_api_get_live_mesh(ctx, this_val);
    if (!m) {
        return JS_EXCEPTION;
    }
    const char *name = "";
    int name_owned = 0;
    if (read_library_name(ctx, argc >= 1 ? argv[0] : JS_UNDEFINED, &name,
                          "library name must be a string", &name_owned) != 0) {
        return JS_EXCEPTION;
    }
    int rc = efx_render_mesh_remove_animation_library(m->handle, name);
    if (name_owned) {
        JS_FreeCString(ctx, name);
    }
    if (rc == EFX_RENDER_ERR_HANDLE) {
        return efx_api_type_error(
            ctx, "removeAnimationLibrary requires a Mesh with a rig");
    }
    if (rc == EFX_RENDER_ERR_NOMEM) {
        return efx_api_generic_error(ctx, "out of memory");
    }
    return JS_UNDEFINED;
}

JSValue efx_js_mesh_getAnimationLibraryNames(JSContext *ctx,
                                             JSValueConst this_val) {
    efxjs_mesh *m = efx_api_get_live_mesh(ctx, this_val);
    if (!m) {
        return JS_EXCEPTION;
    }
    int n = efx_render_mesh_library_count(m->handle);
    if (n < 0) {
        return efx_api_type_error(ctx, "expected a live Mesh");
    }
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < n; i++) {
        const char *name = efx_render_mesh_library_name(m->handle, i);
        JS_SetPropertyUint32(ctx, arr, (uint32_t)i,
                             JS_NewString(ctx, name ? name : ""));
    }
    return arr;
}

/* --------------------------------------------------------- rig queries */

JSValue efx_js_mesh_getJointCount(JSContext *ctx, JSValueConst this_val) {
    efxjs_mesh *m = efx_api_get_live_mesh(ctx, this_val);
    if (!m) {
        return JS_EXCEPTION;
    }
    int n = efx_render_mesh_joint_count(m->handle);
    if (n < 0) {
        return efx_api_type_error(ctx, "expected a live Mesh");
    }
    return JS_NewInt32(ctx, n);
}

JSValue efx_js_mesh_getJointNames(JSContext *ctx, JSValueConst this_val) {
    efxjs_mesh *m = efx_api_get_live_mesh(ctx, this_val);
    if (!m) {
        return JS_EXCEPTION;
    }
    int n = efx_render_mesh_joint_count(m->handle);
    if (n < 0) {
        return efx_api_type_error(ctx, "expected a live Mesh");
    }
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < n; i++) {
        const char *name = efx_render_mesh_joint_name(m->handle, i);
        JS_SetPropertyUint32(ctx, arr, (uint32_t)i,
                             JS_NewString(ctx, name ? name : ""));
    }
    return arr;
}

static int read_joint_arg(JSContext *ctx, efxjs_mesh *m, JSValueConst v,
                          int *out) {
    int count = efx_render_mesh_joint_count(m->handle);
    if (count <= 0) {
        efx_api_type_error(ctx, "expected a Mesh with a rig");
        return -1;
    }
    if (JS_IsString(v)) {
        const char *name = JS_ToCString(ctx, v);
        if (!name) {
            return -1;
        }
        int j = efx_render_mesh_find_joint(m->handle, name);
        JS_FreeCString(ctx, name);
        if (j < 0) {
            efx_api_plain_error(ctx, "unknown joint name");
            return -1;
        }
        *out = j;
        return 0;
    }
    if (JS_IsNumber(v)) {
        double d = 0;
        JS_ToFloat64(ctx, &d, v);
        if (!isfinite(d) || d != floor(d) || d < 0 ||
            d >= (double)count) {
            efx_api_range_error(ctx, "joint index out of range");
            return -1;
        }
        *out = (int)d;
        return 0;
    }
    efx_api_type_error(ctx, "joint must be a name or index");
    return -1;
}

static JSValue mesh_matrix_query(JSContext *ctx, JSValueConst this_val,
                                 int argc, JSValueConst *argv, int skin) {
    efxjs_mesh *m = efx_api_get_live_mesh(ctx, this_val);
    if (!m) {
        return JS_EXCEPTION;
    }
    if (argc < 1) {
        return efx_api_type_error(ctx, "joint query requires a joint");
    }
    int joint = 0;
    if (read_joint_arg(ctx, m, argv[0], &joint) != 0) {
        return JS_EXCEPTION;
    }
    float mat[16];
    int rc = skin ? efx_render_mesh_skin_matrix(m->handle, joint, mat)
                  : efx_render_mesh_joint_matrix(m->handle, joint, mat);
    if (rc == EFX_RENDER_ERR_HANDLE) {
        return efx_api_type_error(ctx, "expected a Mesh with a rig");
    }
    if (rc == EFX_RENDER_ERR_INDEX) {
        return efx_api_range_error(ctx, "joint index out of range");
    }
    if (rc != EFX_RENDER_OK) {
        return efx_api_generic_error(ctx, "joint query failed");
    }
    JSValue arr = JS_NewArray(ctx);
    for (int i = 0; i < 16; i++) {
        JS_SetPropertyUint32(ctx, arr, (uint32_t)i,
                             JS_NewFloat64(ctx, mat[i]));
    }
    return arr;
}

JSValue efx_js_mesh_jointMatrix(JSContext *ctx, JSValueConst this_val,
                                int argc, JSValueConst *argv) {
    return mesh_matrix_query(ctx, this_val, argc, argv, 0);
}

JSValue efx_js_mesh_skinMatrix(JSContext *ctx, JSValueConst this_val,
                               int argc, JSValueConst *argv) {
    return mesh_matrix_query(ctx, this_val, argc, argv, 1);
}
