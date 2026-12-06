/*
 * EFX 3D mesh shader — single shader source for all platforms
 * (ADR 0021), transpiled by the pinned sokol-shdc into shaders/mesh.h.
 *
 * F4a cooked fill: world-space Phong (design D1/D7, ADR 0026). Ambient +
 * diffuse + specular (Blinn-Phong) + emissive over the fixed light bank;
 * albedo = vertex color × tint. Positions arrive in clip space (MVP
 * premultiplied on the CPU, design D3/D7 — the D3D11/Metal depth-range
 * remap is folded into the MVP by the platform layer, not by per-backend
 * shader code). Normals are transformed by a CPU-computed normal matrix.
 *
 * F4b: four per-channel maps sample at the interpolated uv and scale their
 * channel's color; a material-level alpha mask discards fragments below 0.5
 * in opaque/mask mode (design D1/D2/D4). Still one uniform-driven shader, no
 * per-material permutations (ADR 0026 upheld): every map sampler is declared
 * and bound, an absent color map binds the engine white texture (sample =
 * (1,1,1,1), neutral), and an absent mask binds the same white texture
 * (alpha 1, never discards).
 *
 * Ambient occlusion: the ambient map has a channel selector, strength, and
 * UV-set selector (ambient_map_params). It may sample the second UV set
 * (uv1) and its red channel may be used as a scalar; the result scales only
 * the ambient term. No extra sampler is added.
 *
 * Alpha modes (material-alpha-modes): mat_params.z carries the material's
 * alphaMode — 0 opaque, 1 mask, 2 blend. Opaque/mask discard on the mask
 * sample below 0.5 and saturate the output alpha to 1; blend never discards
 * and honors fragment alpha = diffuse.a × vertex alpha × tint alpha (glTF
 * BLEND semantics; the mask does not cut out in blend mode).
 *
 * Toon diffuse (add-toon-shading): toon_params carries the material's
 * threshold, softness, and enabled flag. When enabled, each light's
 * geometric max(N·L, 0) factor is replaced by a clamped smoothstep between
 * the band edges, or a hard step when softness is 0. Ambient, emissive,
 * specular, shadows, and fog are unchanged; the disabled branch returns the
 * original N·L factor exactly.
 */

@vs mesh_vs
layout(binding=0) uniform vs_params {
    mat4 mvp;         /* clip = mvp * pos (premultiplied VP × model) */
    mat4 model;       /* object -> world */
    mat4 normal_mat;  /* transpose(inverse(mat3(model))) as mat4 */
    mat4 shadow_matrix; /* world -> shadow uvz (0..1, backend-folded on CPU) */
    vec4 shadow_vs;   /* x = world-space normal offset, yzw reserved */
};

/* Slot order is consumed-first (pos, color, then normal, uv): every slot is
   declared and bound by the pipeline so the layout matches the compiled
   input signature on D3D11/Metal; normal/uv are consumed by lighting/maps. */
in vec3 a_pos;
in vec4 a_color;
in vec3 a_normal;
in vec2 a_uv;
in vec2 a_uv1;

out vec3 efx_world_pos;
out vec3 efx_normal;
out vec4 efx_color;
out vec2 efx_uv;
out vec2 efx_uv1;
out vec4 efx_shadow_pos;
flat out vec4 efx_inst_tint;

void main() {
    vec4 wp = model * vec4(a_pos, 1.0);
    vec3 wn = (normal_mat * vec4(a_normal, 0.0)).xyz;
    efx_world_pos = wp.xyz;
    efx_normal = wn;
    efx_color = a_color;
    efx_uv = a_uv;
    efx_uv1 = a_uv1;
    efx_inst_tint = vec4(1.0);
    /* Normal offset before projection reduces self-shadow acne without a
       backend depth-bias unit. The matrix already carries the y-flip and
       depth-range folds for this backend. */
    float wn_len = length(wn);
    vec3 n = wn_len > 0.0 ? wn / wn_len : vec3(0.0);
    vec3 sw = wp.xyz + n * shadow_vs.x;
    efx_shadow_pos = shadow_matrix * vec4(sw, 1.0);
    gl_Position = mvp * vec4(a_pos, 1.0);
}
@end

/* Instanced mesh vertex stage: the shared camera/light/fog/material state is
 * in the uniform blocks, while the CPU-composed MVP, model matrix, and tint
 * arrive once per instance. The normal matrix is the cofactor of the model's
 * upper-left 3x3; the fragment shader normalizes it, so the determinant scale
 * cancels and the direction matches the CPU inverse-transpose. */
@vs mesh_inst_vs
layout(binding=0) uniform vs_inst_params {
    mat4 shadow_matrix; /* world -> shadow uvz (backend folds already applied) */
    vec4 shadow_vs;     /* x = world-space normal offset, yzw reserved */
};

in vec3 a_pos;
in vec4 a_color;
in vec3 a_normal;
in vec2 a_uv;
in vec2 a_uv1;

in vec4 a_inst_mvp0;
in vec4 a_inst_mvp1;
in vec4 a_inst_mvp2;
in vec4 a_inst_mvp3;
in vec4 a_inst_model0;
in vec4 a_inst_model1;
in vec4 a_inst_model2;
in vec4 a_inst_model3;
in vec4 a_inst_tint;

out vec3 efx_world_pos;
out vec3 efx_normal;
out vec4 efx_color;
out vec2 efx_uv;
out vec2 efx_uv1;
out vec4 efx_shadow_pos;
flat out vec4 efx_inst_tint;

void main() {
    mat4 mvp = mat4(a_inst_mvp0, a_inst_mvp1, a_inst_mvp2, a_inst_mvp3);
    mat4 model = mat4(a_inst_model0, a_inst_model1, a_inst_model2,
                      a_inst_model3);
    vec4 wp = model * vec4(a_pos, 1.0);

    mat3 m = mat3(model);
    vec3 cof0 = cross(m[1], m[2]);
    vec3 cof1 = cross(m[2], m[0]);
    vec3 cof2 = cross(m[0], m[1]);
    vec3 wn = cof0 * a_normal.x + cof1 * a_normal.y + cof2 * a_normal.z;

    efx_world_pos = wp.xyz;
    efx_normal = wn;
    efx_color = a_color;
    efx_uv = a_uv;
    efx_uv1 = a_uv1;
    efx_inst_tint = a_inst_tint;
    float wn_len = length(wn);
    vec3 n = wn_len > 0.0 ? wn / wn_len : vec3(0.0);
    vec3 sw = wp.xyz + n * shadow_vs.x;
    efx_shadow_pos = shadow_matrix * vec4(sw, 1.0);
    gl_Position = mvp * vec4(a_pos, 1.0);
}
@end

@fs mesh_fs
layout(binding=1) uniform fs_params {
    vec4 tint;            /* drawMesh tint */
    vec4 ambient;         /* material ambient (rgb) */
    vec4 diffuse;         /* material diffuse (rgb) */
    vec4 specular;        /* material specular (rgb) */
    vec4 emissive;        /* material emissive (rgb) */
    vec4 mat_params;      /* x = shininess, y = unlit flag (1 = bypass lighting),
                             z = alpha mode (0 opaque, 1 mask, 2 blend) */
    vec4 ambient_map_params; /* x = strength, y = uv set (0 uv0, 1 uv1),
                                z = channel (0 rgb, 1 red), w reserved */
    vec4 toon_params;     /* x = threshold, y = softness, z = enabled (1/0),
                             w reserved */
    vec4 camera_pos;      /* xyz = eye position */
    vec4 point_pos[4];    /* xyz = position, w = range (0 = no falloff) */
    vec4 point_color[4];  /* rgb = color, w = enabled (1/0) */
    vec4 dir_dir;         /* xyz = travel direction, w = enabled (1/0) */
    vec4 dir_color;       /* rgb = color */
    vec4 fog_color;       /* rgb = fog color, a = enabled (1/0) */
    vec4 fog_params;      /* x = mode (0 linear, 1 exp, 2 exp2), y = density,
                             z = near, w = far (lit path only; unlit is
                             fog-free — skyboxes render unlit) */
    vec4 shadow_params;   /* x = shadows enabled (1/0), y = depth bias,
                             z = shadow texel size, w reserved */
};

layout(binding=0) uniform texture2D efx_map_ambient;
layout(binding=0) uniform sampler efx_smp_ambient;
layout(binding=1) uniform texture2D efx_map_diffuse;
layout(binding=1) uniform sampler efx_smp_diffuse;
layout(binding=2) uniform texture2D efx_map_specular;
layout(binding=2) uniform sampler efx_smp_specular;
layout(binding=3) uniform texture2D efx_map_emissive;
layout(binding=3) uniform sampler efx_smp_emissive;
layout(binding=4) uniform texture2D efx_map_alpha;
layout(binding=4) uniform sampler efx_smp_alpha;
@sampler_type efx_smp_shadow comparison
layout(binding=5) uniform texture2D efx_map_shadow;
layout(binding=5) uniform sampler efx_smp_shadow;

in vec3 efx_world_pos;
in vec3 efx_normal;
in vec4 efx_color;
in vec2 efx_uv;
in vec2 efx_uv1;
in vec4 efx_shadow_pos;
flat in vec4 efx_inst_tint;

out vec4 frag_color;

/* Fixed 3x3 percentage-closer filter around the projected fragment, rotated
   per fragment by one of four constant rotations. The rotation is selected by
   exact screen-space integer parity, not a float hash, so every backend
   evaluates the same tap pattern (the golden comparison cannot pin a
   backend-dependent angle). The comparison sampler is configured LESS_EQUAL:
   1 = lit, 0 = occluded. Out-of-map fragments are treated as fully lit. */
float efx_shadow_factor() {
    if (shadow_params.x < 0.5 || efx_shadow_pos.w <= 0.0) {
        return 1.0;
    }
    vec3 uvd = efx_shadow_pos.xyz / efx_shadow_pos.w;
    if (uvd.x < 0.0 || uvd.x > 1.0 || uvd.y < 0.0 || uvd.y > 1.0 ||
        uvd.z > 1.0) {
        return 1.0;
    }
    float ref = clamp(uvd.z - shadow_params.y, 0.0, 1.0);
    vec2 texel = vec2(shadow_params.z);
    /* literal rotations for 0, 22.5, 45 and 67.5 degrees (column-major);
       a constant table keeps the pattern identical across backends */
    const mat2 rot[4] = mat2[4](
        mat2(1.0, 0.0, 0.0, 1.0),
        mat2(0.923880, 0.382683, -0.382683, 0.923880),
        mat2(0.707107, 0.707107, -0.707107, 0.707107),
        mat2(0.382683, 0.923880, -0.923880, 0.382683));
    ivec2 p = ivec2(gl_FragCoord.xy);
    mat2 r = rot[(p.x & 1) + 2 * (p.y & 1)];
    float sum = 0.0;
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            vec2 offset = r * (vec2(float(x), float(y)) * texel);
            sum += texture(sampler2DShadow(efx_map_shadow, efx_smp_shadow),
                           vec3(uvd.xy + offset, ref));
        }
    }
    return sum / 9.0;
}

/* Toon diffuse transfer: disabled returns x unchanged; a back-facing light
   contributes nothing even at threshold 0; the enabled path is a clamped
   Hermite smoothstep, or a hard step when the band collapses. */
float efx_toon_ramp(float x) {
    if (toon_params.z < 0.5) {
        return x;
    }
    if (x <= 0.0) {
        return 0.0;
    }
    float e0 = clamp(toon_params.x - toon_params.y, 0.0, 1.0);
    float e1 = clamp(toon_params.x + toon_params.y, 0.0, 1.0);
    if (e1 <= e0) {
        return x >= toon_params.x ? 1.0 : 0.0;
    }
    return smoothstep(e0, e1, x);
}

/* one light contribution: albedo already includes material diffuse ×
   vertex color × tint; specular is not modulated by the albedo; the
   per-channel map factors are folded into the channel colors (F4b D1) */
vec3 efx_light_term(vec3 N, vec3 V, vec3 L, float atten, vec3 light_color,
                    vec3 albedo, vec3 diff_c, vec3 spec_c) {
    float ndl = efx_toon_ramp(max(dot(N, L), 0.0));
    vec3 H = normalize(L + V);
    float ndh = max(dot(N, H), 0.0);
    float sp = pow(ndh, mat_params.x);
    return (diff_c * albedo * ndl + spec_c * sp) * light_color * atten;
}

void main() {
    /* tint_total combines the draw-level tint uniform with the flat
       per-instance tint (1 for the non-instanced program), so both paths do
       the same multiply at the same stage. */
    vec4 tint_total = tint * efx_inst_tint;
    /* fetch order (playback-quick-wins D5): mask + diffuse first, so the
       unlit early-out below skips the three color-map fetches it never
       reads; the lit path samples the rest after the branch. Identical
       output to sampling all five up front. */
    float mask_alpha = texture(sampler2D(efx_map_alpha, efx_smp_alpha), efx_uv).a;
    if (mat_params.z < 1.5 && mask_alpha < 0.5) {
        discard; /* binary alpha-mask cutout, opaque/mask modes only */
    }
    /* alpha modes: opaque/mask render fully opaque; blend honors the alpha
       product (diffuse.a × vertex alpha × tint alpha) */
    float out_a = mat_params.z > 1.5
                      ? clamp(diffuse.a * efx_color.a * tint_total.a, 0.0, 1.0)
                      : 1.0;
    vec3 m_dif = texture(sampler2D(efx_map_diffuse, efx_smp_diffuse), efx_uv).rgb;
    vec3 albedo = efx_color.rgb * tint_total.rgb;
    if (mat_params.y > 0.5) {
        /* unlit (F14+): diffuse color × map × albedo; no light contribution.
           alpha mask and output alpha already handled above, blend is
           pipeline state, so this is the whole shading path. */
        frag_color = vec4(clamp(diffuse.rgb * m_dif * albedo, 0.0, 1.0), out_a);
        return;
    }
    vec2 uv_amb = ambient_map_params.y > 0.5 ? efx_uv1 : efx_uv;
    vec4 amb_sample = texture(sampler2D(efx_map_ambient, efx_smp_ambient),
                              uv_amb);
    vec3 amb_scalar = ambient_map_params.z > 0.5
                          ? amb_sample.rrr
                          : amb_sample.rgb;
    vec3 m_amb = mix(vec3(1.0), amb_scalar, ambient_map_params.x);
    vec3 m_spe = texture(sampler2D(efx_map_specular, efx_smp_specular), efx_uv).rgb;
    vec3 m_emi = texture(sampler2D(efx_map_emissive, efx_smp_emissive), efx_uv).rgb;
    vec3 diff_c = diffuse.rgb * m_dif;
    vec3 spec_c = specular.rgb * m_spe;
    vec3 N = normalize(efx_normal);
    vec3 V = normalize(camera_pos.xyz - efx_world_pos);
    vec3 col = ambient.rgb * m_amb * albedo + emissive.rgb * m_emi;
    for (int i = 0; i < 4; i++) {
        if (point_color[i].w > 0.5) {
            vec3 to_light = point_pos[i].xyz - efx_world_pos;
            float d = length(to_light);
            vec3 L = d > 0.0 ? to_light / d : vec3(0.0, 1.0, 0.0);
            float range = point_pos[i].w;
            float atten = range > 0.0 ? clamp(1.0 - d / range, 0.0, 1.0) : 1.0;
            col += efx_light_term(N, V, L, atten, point_color[i].rgb, albedo,
                                  diff_c, spec_c);
        }
    }
    if (dir_dir.w > 0.5) {
        vec3 L = normalize(-dir_dir.xyz);
        col += efx_light_term(N, V, L, 1.0, dir_color.rgb, albedo,
                              diff_c, spec_c) * efx_shadow_factor();
    }
    vec3 lit = clamp(col, 0.0, 1.0);
    if (fog_color.a > 0.5) {
        /* fog (lit path only; the unlit branch above returned fog-free):
           distance factor per mode, then blend toward the fog color —
           alpha untouched */
        float fd = length(camera_pos.xyz - efx_world_pos);
        float ff;
        if (fog_params.x < 0.5) {
            ff = clamp((fd - fog_params.z) / (fog_params.w - fog_params.z),
                       0.0, 1.0);
        } else if (fog_params.x < 1.5) {
            ff = 1.0 - exp(-fog_params.y * fd);
        } else {
            float k = fog_params.y * fd;
            ff = 1.0 - exp(-k * k);
        }
        lit = mix(lit, fog_color.rgb, ff);
    }
    frag_color = vec4(lit, out_a);
}
@end

@program mesh mesh_vs mesh_fs
@program mesh_inst mesh_inst_vs mesh_fs
