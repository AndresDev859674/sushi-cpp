#include "mode_fragments.hpp"

namespace sushi::shaders::legacy {

const char* lightmapOnlyFragment() {
    return R"GLSL(
vec4 sushiShadeLightmapOnly(vec2 uv) {
    // sLightmapDOF.ssh NormalFastRT0 / oLightmapSkDOF.ssh NormalFastRT*:
    // output lightmap only, no base, FastRT, specular, or depth blur.
    vec3 cLight = u_lightmap_set == 1 ? texture2D(u_lightmap, uv).rgb
                                      : texture2D(u_base, uv).rgb;
    return vec4(cLight, u_opacity);
}
)GLSL";
}

const char* lightmapBaseFragment() {
    return R"GLSL(
vec4 sushiShadeLightmapBase(vec2 uv) {
    // sBaseLightmapDOF / oBaseLightmapSkDOF Normal*: base * lightmap.
    vec3 cBase = texture2D(u_base, uv).rgb;
    vec3 cLight = u_lightmap_set == 1 ? texture2D(u_lightmap, uv).rgb : cBase;
    return vec4(cBase * cLight, 1.0);
}
)GLSL";
}

const char* lightmapIlluminateFragment() {
    return R"GLSL(
vec4 sushiShadeLightmapIlluminate(vec2 uv) {
    // sBaseLightmapIlluminateDOF NormalFastRT0:
    // illuminate(fc, bc) = bc * lerp(2*fc, 1, dot(0.3,0.59,0.11; fc)).
    vec3 cBase = texture2D(u_base, uv).rgb;
    vec3 fc = u_lightmap_set == 1 ? texture2D(u_lightmap, uv).rgb : cBase;
    float fa = dot(vec3(0.3, 0.59, 0.11), fc);
    return vec4(cBase * mix(2.0 * fc, vec3(1.0), fa), 1.0);
}
)GLSL";
}

const char* lightmapEnvFragment() {
    return R"GLSL(
vec4 sushiShadeLightmapEnv(vec2 uv) {
    // sBaseLightmapMetalDOF NormalFastRT0: cLight + lerp(0.5, 1, specular) * cEnv.
    // Specular from the strand lighting is not ported; use the low 0.5 end.
    vec3 cLight = u_lightmap_set == 1 ? texture2D(u_lightmap, uv).rgb : texture2D(u_base, uv).rgb;
    vec3 n = normalize(v_normal);
    vec3 viewDir = normalize(u_camera_pos - v_world_pos);
    vec3 refl = normalize(2.0 * dot(viewDir, n) * n - viewDir);
    vec3 env = u_cube_set == 1 ? textureCube(u_cube, refl).rgb : vec3(0.0);
    return vec4(cLight + 0.5 * env, 1.0);
}
)GLSL";
}

}  // namespace sushi::shaders::legacy
