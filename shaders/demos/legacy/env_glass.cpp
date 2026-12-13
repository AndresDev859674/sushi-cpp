#include "mode_fragments.hpp"

namespace sushi::shaders::legacy {

const char* envGlassFragment() {
    return R"GLSL(
vec4 sushiShadeEnvGlass(vec2 uv) {
    // sChandelierGlass / env-glass approximation: incandescent + fresnel env.
    vec4 incandescent = u_texture_set == 1 ? texture2D(u_base, uv) : vec4(u_base_color, 1.0);
    vec3 n = normalize(v_normal);
    vec3 viewDir = normalize(u_camera_pos - v_world_pos);
    vec3 refl = normalize(2.0 * dot(viewDir, n) * n - viewDir);
    vec3 env = u_cube_set == 1 ? textureCube(u_cube, refl).rgb : vec3(0.15, 0.18, 0.22);
    float ndv = clamp(dot(n, viewDir), 0.0, 1.0);
    float fresnel = pow(1.0 - ndv, 4.0) * 0.95 + 0.05;
    float alpha = u_texture_set == 1 ? (0.5 * incandescent.a) : clamp(0.15 + fresnel * 0.55, 0.1, 0.85);
    return vec4(incandescent.rgb + 2.0 * fresnel * env, alpha);
}
)GLSL";
}

const char* colorVertexFragment() {
    return R"GLSL(
vec4 sushiShadeColorVertex(vec2 uv) {
    // sColorDOF NormalFastRT0: o.rgb = baseColor (COLOR1). Only COLOR0 is
    // carried today, so this is the closest available interpolated color.
    return vec4(v_color.rgb, 1.0);
}
)GLSL";
}

}  // namespace sushi::shaders::legacy
