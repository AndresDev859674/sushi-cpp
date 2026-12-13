#include "shader_source.hpp"

#include "../includes/si_filter.h"

namespace sushi::shaders {

const std::string& presentVertex() {
    // GLSL 120 has no gl_VertexID; fullscreen quads are provided as geometry.
    static const std::string source = R"GLSL(#version 120
attribute vec2 a_pos;    // clip space
attribute vec2 a_uv;
varying vec2 v_uv;
void main() {
    gl_Position = vec4(a_pos, 0.0, 1.0);
    v_uv = a_uv;
}
)GLSL";
    return source;
}

const std::string& presentFragment() {
    // Translated from sushi-engine present.wgsl `fs`: output opaque copy.
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_image;
varying vec2 v_uv;
void main() {
    vec3 c = texture2D(u_image, v_uv).rgb;
    gl_FragColor = vec4(c, 1.0);   // scene alpha holds shadow data; output always opaque
}
)GLSL";
    return source;
}

const std::string& bloomBrightFragment() {
    // Glow/bloom helpers (bright pass, separable blur, composite). The original
    // Sushi glow is per-object with `RenderGlow`; this is a global approximation.
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_image;
varying vec2 v_uv;
void main() {
    vec4 c = texture2D(u_image, v_uv);
    float l = dot(c.rgb, vec3(0.3, 0.59, 0.11));
    float k = max(l - 0.55, 0.0) / max(l, 1e-4);
    gl_FragColor = vec4(c.rgb * k, 1.0);
}
)GLSL";
    return source;
}

const std::string& bloomBlurFragment() {
    static const std::string source = std::string(SUSHI_GLSL_VERSION_120) +
        "uniform sampler2D u_image;\n"
        "uniform vec2 u_texel;\n"
        "varying vec2 v_uv;\n" +
        sushi_si_filter_snippet() +
        "void main() {\n"
        "    gl_FragColor = vec4(siFilterGaussian9(u_image, v_uv, u_texel), 1.0);\n"
        "}\n";
    return source;
}

const std::string& bloomCompositeFragment() {
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_scene;
uniform sampler2D u_bloom;
uniform float u_strength;
varying vec2 v_uv;
void main() {
    vec4 scene = texture2D(u_scene, v_uv);
    vec3 bloom = texture2D(u_bloom, v_uv).rgb;
    gl_FragColor = vec4(scene.rgb + bloom * u_strength, 1.0);
}
)GLSL";
    return source;
}

const std::string& copyFragment() {
    // Translated from sushi-engine copy.wgsl.
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_source;
varying vec2 v_uv;
void main() {
    gl_FragColor = texture2D(u_source, v_uv);
}
)GLSL";
    return source;
}

const std::string& overlayVertex() {
    // Translated from sushi-engine overlay.wgsl.
    static const std::string source = R"GLSL(#version 120
attribute vec2 a_pos;
attribute vec2 a_uv;
attribute vec4 a_color;
varying vec2 v_uv;
varying vec4 v_color;
void main() {
    gl_Position = vec4(a_pos, 0.0, 1.0);
    v_uv = a_uv;
    v_color = a_color;
}
)GLSL";
    return source;
}

const std::string& overlayFragment() {
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_image;
varying vec2 v_uv;
varying vec4 v_color;
void main() {
    gl_FragColor = texture2D(u_image, v_uv) * v_color;
}
)GLSL";
    return source;
}

}  // namespace sushi::shaders
