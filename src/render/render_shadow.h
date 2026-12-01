#ifndef EFX_RENDER_SHADOW_H
#define EFX_RENDER_SHADOW_H

/*
 * Pure-C directional shadow-camera fitting and matrix composition.
 *
 * The render module owns this math so it can be unit-tested headlessly; the
 * platform layer owns the GPU depth map and pass. Conventions:
 *
 *   - `raster` is the light view-projection used to render the depth map. It
 *     has the ADR 0025 depth fold applied on origin_top_left backends and the
 *     ADR 0028 y-flip applied on GL-family render targets.
 *   - `lookup` maps world space to shadow-map `uvz` in [0,1] (x/y at the
 *     fragment's projected position, z as the normalized depth). It is the
 *     same matrix on every backend; the raster-side folds make it agree.
 *
 * Both matrices are column-major float[16], GL convention before folding.
 */

#include "render/render.h"

/* fixed engine-owned shadow-map side and near-fit range (capability
 * `shadows`); the fit spends the map on the near view instead of the whole
 * camera far plane */
#define EFX_SHADOW_MAP_SIZE 2048
#define EFX_SHADOW_DISTANCE 30.0f

typedef struct efx_shadow_bounds {
    float min[3];
    float max[3];
} efx_shadow_bounds;

typedef struct efx_shadow_fit {
    float raster[16];    /* light view-projection for the depth pass */
    float lookup[16];    /* world -> shadow uvz for receivers */
    float texel_world;   /* world units per shadow texel */
    float depth_bias;    /* receiver depth bias in normalized [0,1] depth */
    float normal_bias;   /* world-space normal offset (1.5 * texel_world) */
    float extent;        /* square orthographic extent in world units */
    float center[3];     /* world-space center of the fitted view box */
    float light_center[2]; /* texel-snapped light-space x/y box center */
} efx_shadow_fit;

/* Fit an orthographic light camera to the near part of `cam`'s view frustum
 * (`max_distance` world units along the view; clamped to the camera's own far
 * plane), with depth coverage extended over `casters` (may be NULL with count
 * 0). `aspect` is the canonical camera aspect. `depth_remap` is the
 * origin_top_left flag; `rt_flip` is the GL-family render-target y-flip flag.
 * Returns 1 on success, 0 for a degenerate camera/light/aspect/map size or
 * non-finite input. */
int efx_shadow_fit_camera(const efx_camera3d *cam, float aspect,
                          const float light_dir[3],
                          const efx_shadow_bounds *casters, int caster_count,
                          float max_distance, int map_size, int depth_remap,
                          int rt_flip, efx_shadow_fit *out);

/* World-space AABB of a local bounds box transformed by a model matrix
 * (8 corners, w-divide). Returns 0 on a non-finite or near-zero w. */
int efx_shadow_world_bounds(const float model[16], const float bmin[3],
                            const float bmax[3], float out_min[3],
                            float out_max[3]);

/* Apply a column-major matrix to a world point (p,1) and divide by w.
 * Returns 0 when w is near zero or a component is non-finite. */
int efx_shadow_transform_point(const float m[16], const float p[3],
                               float out_uvz[3]);

#endif
