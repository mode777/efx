/*
 * EFX directional-shadow caster shader — single source for all platforms
 * (ADR 0021), compiled by the pinned sokol-shdc into shaders/shadow.h.
 *
 * The shadow pass is depth-only: the pipeline has no color attachments
 * (`color_count == 0`), and the fragment stage only performs the optional
 * alpha-mask discard. `light_mvp` is the CPU-composed light view-projection
 * (including the ADR 0025 depth fold and the ADR 0028 render-target y-flip)
 * multiplied by the model matrix.
 *
 * The fragment output is declared to keep the shader a regular render
 * program; the depth-only pipeline discards it.
 */

@vs shadow_vs
layout(binding=0) uniform shadow_vs_params {
    mat4 light_mvp; /* light view-projection * model */
};

/* all four slots are declared so the pipeline input layout matches the
   generated signature on D3D11/Metal; normal/color are unused here */
in vec3 a_pos;
in vec4 a_color;
in vec3 a_normal;
in vec2 a_uv;

out vec2 efx_uv;

void main() {
    efx_uv = a_uv;
    gl_Position = light_mvp * vec4(a_pos, 1.0);
}
@end

@fs shadow_fs
layout(binding=1) uniform shadow_fs_params {
    vec4 shadow_params; /* x = alpha-mask enabled (1/0) */
};

layout(binding=0) uniform texture2D shadow_alpha_map;
layout(binding=0) uniform sampler shadow_alpha_smp;

in vec2 efx_uv;
out vec4 frag_color;

void main() {
    if (shadow_params.x > 0.5) {
        float a = texture(sampler2D(shadow_alpha_map, shadow_alpha_smp), efx_uv).a;
        if (a < 0.5) {
            discard;
        }
    }
    frag_color = vec4(0.0);
}
@end

@program shadow shadow_vs shadow_fs
