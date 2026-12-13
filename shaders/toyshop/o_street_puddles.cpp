#include "shader_modules.hpp"

namespace sushi::shaders::toyshop {

const char* streetPuddlesFragment() {
    return R"GLSL(
vec4 sushiShadeStreetPuddles(vec2 uv) {
    // Shaders/ToyShop/oStreetPuddlesSk.ssh pixel shader:
    //   cOut = base * (diffuse + 0.6*lightmap * normal.z) + specular
    //          + 0.75 * reflection
    //   final = fog(cOut); output = ToneMapHDRColor(final)
    // The gloss and puddle-mask textures are bound when present; otherwise the
    // bump normal is used as an honest fallback.
    vec3 cBase = texture2D(u_base, uv).rgb;
    vec3 n = tsComputeBumpNormal(uv);
    vec3 cLightMap = u_lightmap_set == 1 ? 0.6 * tsDecode1010102HDR(texture2D(u_lightmap, vec2(v_texcoord1.x, 1.0 - v_texcoord1.y))) : u_ambient;

    float gloss = u_gloss_set == 1 ? texture2D(u_gloss, uv).r : clamp(n.z, 0.0, 1.0);
    float puddle = u_puddle_set == 1 ? texture2D(u_puddle, uv).r : gloss;
    vec3 cReflection = tsSampleReflection(uv, n, gloss * (0.35 + 0.65 * puddle));

    vec3 cOut = cBase * (cLightMap * n.z) + 0.75 * cReflection;
    vec4 cFinal = tsComputeFoggedColor(cOut, u_opacity, tsComputeFogFactor(v_world_pos));
    return vec4(tsToneMapHDRColor(cFinal.rgb), cFinal.a);
}
)GLSL";
}

}  // namespace sushi::shaders::toyshop
