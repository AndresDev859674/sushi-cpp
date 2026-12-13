#include "mode_fragments.hpp"

namespace sushi::shaders::legacy {

const char* fullBrightFragment() {
    return R"GLSL(
vec4 sushiShadeFullBright(vec2 uv) {
    // ToyShop/oBaseFullBrightSk.ssh Normal*:
    // `o.rgb = ToneMapHDRColor(cBase * 2.0); o.a = fGlowAmount`.
    // iHDR `ToneMapHDRColor(cIn) = cIn * 0.25` => `cBase * 0.5`.
    vec3 cBase = texture2D(u_base, uv).rgb;
    return vec4(cBase * 0.5, u_opacity);
}
)GLSL";
}

const char* gasSignFullBrightFragment() {
    return R"GLSL(
vec4 sushiShadeGasSignFullBright(vec2 uv) {
    // ToyShop/oGasSignAnimFullBrightSk.ssh Normal*:
    // attenuate `cBase`, then `ToneMapHDRColor(cBase); o.a=fGlowAmount`.
    float glow = u_opacity;
    vec3 cBase = texture2D(u_base, uv).rgb;
    cBase *= (1.0 - 0.5 * glow);
    return vec4(cBase * 0.25, glow);
}
)GLSL";
}

}  // namespace sushi::shaders::legacy
