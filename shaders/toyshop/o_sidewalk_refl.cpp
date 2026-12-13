#include "shader_modules.hpp"

namespace sushi::shaders::toyshop {

const char* sidewalkReflFragment() {
    return R"GLSL(
vec4 sushiShadeSidewalkRefl(vec2 uv) {
    // Shaders/ToyShop/oSidewalkRefl.ssh pixel shader:
    //   cOut = (diffuse + lightmap * normal.z) * albedo + specular
    //          + 0.75 * reflection
    //   output = ToneMapHDRColor(cOut)
    // The Fresnel-weighted reflection uses the gloss map when bound.
    vec3 cBase = texture2D(u_base, uv).rgb;
    vec3 n = tsComputeBumpNormal(uv);
    vec3 cLightMap = u_lightmap_set == 1 ? tsDecode1010102HDR(texture2D(u_lightmap, vec2(v_texcoord1.x, 1.0 - v_texcoord1.y))) : u_ambient;

    vec3 viewDir = normalize(u_camera_pos - v_world_pos);
    float fresnel = pow(1.0 - clamp(dot(n, viewDir), 0.0, 1.0), 4.0) * 0.95 + 0.05;
    float gloss = u_gloss_set == 1 ? texture2D(u_gloss, uv).r : clamp(n.z, 0.0, 1.0);
    vec3 cReflection = tsSampleReflection(uv, n, gloss * fresnel);

    vec3 cOut = cBase * cLightMap * n.z + 0.75 * cReflection;
    vec4 cFinal = tsComputeFoggedColor(cOut, u_opacity, tsComputeFogFactor(v_world_pos));
    return vec4(tsToneMapHDRColor(cFinal.rgb), cFinal.a);
}
)GLSL";
}

}  // namespace sushi::shaders::toyshop
