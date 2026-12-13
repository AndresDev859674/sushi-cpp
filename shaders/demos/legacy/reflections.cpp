#include "mode_fragments.hpp"

namespace sushi::shaders::legacy {

const char* planarReflectionFragment() {
    return R"GLSL(
vec4 sushiShadePlanarReflection(vec2 uv, bool table) {
    // Rhino/rFloor.ssh / rTable.ssh Normal*:
    // lightmap diffuse + Fresnel-weighted projected `tReflection`.
    // Multi-UV bump coordinates + rendered tLuminosity are not yet available;
    // use base UV and the available reflection target.
    vec3 cLight = texture2D(u_base, uv).rgb;
    vec3 cBump = texture2D(u_bump, uv).xyz;
    vec3 tn = normalize(vec3(cBump.xy * 2.0 - 1.0, sqrt(max(0.0, 1.0 - dot(cBump.xy * 2.0 - 1.0, cBump.xy * 2.0 - 1.0)))));
    vec3 n = normalize(v_normal);
    vec3 T = length(v_tangent) > 0.0001 ? normalize(v_tangent) : vec3(1.0, 0.0, 0.0);
    vec3 B = length(v_binormal) > 0.0001 ? normalize(v_binormal) : vec3(0.0, 1.0, 0.0);
    n = normalize(T * tn.x + B * tn.y + n * tn.z);
    vec3 viewDir = normalize(u_camera_pos - v_world_pos);
    float ndv = clamp(dot(n, viewDir), 0.0, 1.0);
    float fresnel = sqrt(pow(1.0 - ndv, 4.0) * 0.95 + 0.05);
    vec2 proj = gl_FragCoord.xy / max(u_resolution, vec2(1.0));
    proj.y = 1.0 - proj.y;
    proj += n.xy * u_reflection_strength;
    vec3 cReflect = u_reflection_set == 1 ? texture2D(u_reflection, proj).rgb : vec3(0.0);
    vec3 specular = cReflect * fresnel;
    vec3 rgb = cLight + specular;
    if (table) rgb += u_reflection_tint;
    return vec4(rgb, 1.0);
}
)GLSL";
}

}  // namespace sushi::shaders::legacy
