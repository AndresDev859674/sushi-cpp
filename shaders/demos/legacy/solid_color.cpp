#include "mode_fragments.hpp"

namespace sushi::shaders::legacy {

const char* solidColorFragment() {
    return R"GLSL(
vec4 sushiShadeSolidColor(vec2 uv) {
    // Rhino/oSolidColorSk.ssh NormalFastRT0 `o.rgb = vColor`.
    // Original also writes DOF output alpha; rendering output here is opaque.
    return vec4(u_base_color, 1.0);
}
)GLSL";
}

}  // namespace sushi::shaders::legacy
