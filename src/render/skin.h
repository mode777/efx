#ifndef EFX_SKIN_H
#define EFX_SKIN_H

/*
 * F7 CPU skinning: bind-local derivation from the F6c rig payload, clip
 * sampling, joint-space FK + skin-matrix palette, and linear-blend skinning.
 *
 * Pure C, no sokol, no quickjs (ADR 0003 module walls); matrices are
 * column-major float[16] and rotations are quaternions xyzw. The functions
 * here are deterministic and shared by the renderer and the CPU-reference
 * unit tests (ADR 0035).
 */

#include "render/render.h"

/* per-joint local TRS: bind pose or a sampled animation override */
typedef struct efx_skin_trs {
    float t[3];
    float r[4]; /* quaternion xyzw */
    float s[3];
} efx_skin_trs;

/* derive per-joint bind-local matrices (joint_count*16, column-major) from
 * inverse_bind + joint_parents: world_bind = inverse(inverse_bind) and
 * local_bind = inverse(world_bind[parent]) * world_bind (root: world_bind);
 * a singular matrix falls back to identity for that joint. 0 ok, -1 bad args */
int efx_skin_bind_local(const efx_rig *rig, float *out);

/* per-joint bind world matrices (joint_count*16): inverse(inverse_bind[j]);
 * singular matrices fall back to identity. 0 ok, -1 bad args. */
int efx_skin_bind_world(const efx_rig *rig, float *out);

/* Evaluate a weighted pose into the skin-matrix palette (joint_count*16):
 * local = bind local overridden by each sampled channel (joint-targeted
 * channels only; non-joint ancestors are ignored), then
 * world = world[parent] * local and palette[j] = world[j] * inverse_bind[j].
 * samples[i].clip indexes rig->clips, time wraps modulo the clip length, and
 * weights normalize engine-side (a single sample ignores its weight). Returns
 * 0 ok, -1 bad rig/palette/NOMEM, -2 bad clip index, -3 negative weight. */
int efx_skin_evaluate(const efx_rig *rig, const efx_pose_sample *samples,
                      int count, float *palette);

/* Same evaluation, additionally copying the joint world matrices
 * (joint_count*16) into `world`; callers use it for the F15 queries. */
int efx_skin_evaluate_world(const efx_rig *rig, const efx_pose_sample *samples,
                            int count, float *palette, float *world);

/* Linear-blend skin one surface: `bind` is the interleaved bind vertices
 * (14 floats/vertex), `out` receives a copy with positions/normals posed.
 * Per-vertex influence weights are normalized; a zero-sum vertex keeps its
 * bind position/normal. */
void efx_skin_surface(const float *bind, int vertex_count,
                      const uint32_t *joints, const float *weights,
                      const float *palette, int joint_count, float *out);

#endif
