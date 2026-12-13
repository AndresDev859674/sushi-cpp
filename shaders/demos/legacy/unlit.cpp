#include "mode_fragments.hpp"

namespace sushi::shaders::legacy {

const char* unlitTextureFragment() {
    return R"GLSL(
vec4 sushiShadeUnlitTexture(vec2 uv) {
    // Rhino/oSkyDomeDOF.ssh Normal*: unlit base image.
    vec3 cLight = texture2D(u_base, uv).rgb;
    return vec4(cLight, 1.0);
}
)GLSL";
}

const char* unlitAddFragment() {
    return R"GLSL(
vec4 sushiShadeUnlitAdd(vec2 uv) {
    // sLightRod.ssh NormalFastRT0: `o.rgb = incandescent + cBase`.
    vec3 incandescent = texture2D(u_base, uv).rgb;
    return vec4(incandescent + u_base_color, u_opacity);
}
)GLSL";
}

}  // namespace sushi::shaders::legacy
