#include "mode_fragments.hpp"

namespace sushi::shaders::legacy {

const char* lampFlareFragment() {
    return R"GLSL(
vec4 sushiShadeLampFlare(vec2 uv, float streetScale) {
    // oLampLightFlareSk / oStreetLightFlareSk Normal*:
    // `o.rgb = ToneMapHDRColor(vColor * cFlare); o.a = cFlare.a` (street: *0.5).
    vec4 cFlare = texture2D(u_base, uv);
    float a = cFlare.a * streetScale;
    return vec4(u_base_color * cFlare.rgb * 0.25, a);
}
)GLSL";
}

const char* lampBulbFragment() {
    return R"GLSL(
vec4 sushiShadeLampBulb(vec2 uv) {
    // oLampLightBulbSk Normal*: `o.rgb = 4.0 * cBaseColor; o.a = cBaseColor.a`.
    return vec4(4.0 * u_base_color, u_opacity);
}
)GLSL";
}

}  // namespace sushi::shaders::legacy
