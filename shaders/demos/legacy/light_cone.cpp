#include "mode_fragments.hpp"

namespace sushi::shaders::legacy {

const char* lightConeFragment() {
    return R"GLSL(
vec4 sushiShadeLightCone(vec2 uv) {
    // ToyShop oLightConeSk: additive volumetric cone.
    // Base texture is packed noise (RGB). Alpha from fresnel edge fade * distance
    // attenuation * scrolling noise. ToneMapHDRColor(x)=x*0.25.
    vec3 n = normalize(v_normal);
    vec3 V = normalize(u_camera_pos - v_world_pos);
    float ndv = abs(dot(n, V));
    float fresnelFade = pow(clamp(ndv, 0.0, 1.0), 2.0);
    float atten = (v_texcoord.y * v_texcoord.y);
    vec2 uv1 = vec2(v_texcoord.x - u_time * 0.1, v_texcoord.y);
    vec2 uv2 = vec2(v_texcoord.x + u_time * 0.05, v_texcoord.y);
    vec3 n1 = u_texture_set == 1 ? texture2D(u_base, vec2(uv1.x, 1.0 - uv1.y)).rgb : vec3(0.5);
    vec3 n2 = u_texture_set == 1 ? texture2D(u_base, vec2(uv2.x, 1.0 - uv2.y)).rgb : vec3(0.5);
    float noise = n1.r * 0.35 + n2.g * 0.35;
    noise = ((1.0 / 0.9) * (noise - 0.1)) / 2.0;
    return vec4(vec3(1.0), clamp(noise, 0.0, 1.0) * fresnelFade * atten);
}
)GLSL";
}

const char* lightConeAngledFragment() {
    return R"GLSL(
vec4 sushiShadeLightConeAngled(vec2 uv) {
    // ToyShop oLightConeAngledSk: angled volumetric cone.
    vec3 n = normalize(v_normal);
    vec3 V = normalize(u_camera_pos - v_world_pos);
    float ndv = abs(dot(n, V));
    float fresnelFade = pow(clamp(ndv, 0.0, 1.0), 2.0);
    float atten = pow(clamp(v_texcoord.y, 0.0, 1.0), 0.7);
    vec2 s1 = vec2(2.0, 1.5) * v_texcoord; s1.x -= (u_time * 0.18);
    vec2 s2 = vec2(2.0, 2.0) * v_texcoord; s2.x += (u_time * 0.21);
    float sn = (u_texture_set == 1 ? texture2D(u_base, vec2(s1.x, 1.0 - s1.y)).r : 0.5)
             + (u_texture_set == 1 ? texture2D(u_base, vec2(s2.x, 1.0 - s2.y)).g : 0.5);
    float noise = 0.10 * (sn - 0.1);
    return vec4(vec3(0.5), clamp(noise, 0.0, 1.0) * fresnelFade * atten);
}
)GLSL";
}

}  // namespace sushi::shaders::legacy
