#include "shader_modules.hpp"

namespace sushi::shaders::toyshop {

const char* wireframeFragment() {
    return R"GLSL(
vec4 sushiShadeWireFrame(vec2 uv) {
    // Shaders/ToyShop/gWireFrame.ssh, "WireFrame" pass:
    // FillMode Wireframe, unlit `vColor` output. The renderer switches the
    // polygon mode to GL_LINE for this draw.
    return vec4(u_base_color, 1.0);
}
)GLSL";
}

}  // namespace sushi::shaders::toyshop
