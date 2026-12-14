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
    // Glow extraction. Toy Shop uses GlowExtractToneMap (0,4,1,0.5) and
    // AllGlowExtractPower; other demos keep the previous luma threshold.
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_image;
uniform int u_use_glow_params;
uniform vec4 u_extract_tone;
uniform float u_extract_power;
uniform float u_glow_alpha;
uniform float u_bloom_knee;
uniform float u_bloom_white;
varying vec2 v_uv;
void main() {
    vec4 c = texture2D(u_image, v_uv);
    if (u_use_glow_params == 1) {
        vec3 e = clamp((c.rgb - u_extract_tone.x) / max(u_extract_tone.y - u_extract_tone.x, 1e-4), 0.0, 1.0) * u_extract_tone.z;
        e = pow(e, vec3(u_extract_power));
        if (u_extract_tone.w == 0.5 && c.a != 0.0) e *= (1.0 + c.a * u_glow_alpha);
        // Soft luminance knee: mid-bright walls do not reach the bloom.
        float l = dot(e, vec3(0.3, 0.59, 0.11));
        e *= smoothstep(u_bloom_knee, u_bloom_white, l);
        gl_FragColor = vec4(e, 1.0);
        return;
    }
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
uniform int u_use_glow_params;
uniform vec4 u_scene_tone;
uniform vec4 u_glow_tone;
uniform float u_glow_scale;
uniform float u_glow_juice;
varying vec2 v_uv;
vec3 glowToneMap(vec3 c, vec4 tm) {
    return clamp((c - tm.x) / max(tm.y - tm.x, 1e-4), 0.0, 1.0) * tm.z;
}
void main() {
    vec4 scene = texture2D(u_scene, v_uv);
    vec3 bloom = texture2D(u_bloom, v_uv).rgb;
    if (u_use_glow_params == 1) {
        vec3 base = glowToneMap(scene.rgb, u_scene_tone);
        vec3 glow = glowToneMap(bloom, u_glow_tone) * u_glow_scale * u_glow_juice;
        vec3 sum = base + glow;
        // Soft shoulder instead of an LDR hard clip.
        gl_FragColor = vec4(sum / (sum + 0.25), 1.0);
        return;
    }
    gl_FragColor = vec4(scene.rgb + bloom * u_strength, 1.0);
}
)GLSL";
    return source;
}

const std::string& brightnessRescaleFragment() {
    // qGlow.ssh ScaleBrightness / GlowToneMapValue. Toy Shop's NoGlowToneMap is
    // (0, 1, 4, 0): saturate(color) * 4. Values come from ShaderParams.sds.
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_image;
uniform vec4 u_tone_map;    // x=min, y=max, z=scale, w=alpha mode
uniform float u_glow_alpha;
varying vec2 v_uv;
void main() {
    vec4 c = texture2D(u_image, v_uv);
    vec3 hdr = clamp((c.rgb - u_tone_map.x) / max(u_tone_map.y - u_tone_map.x, 1e-4), 0.0, 1.0) * u_tone_map.z;
    // Soft shoulder: preserve shadows, roll highlights off instead of hard clipping
    // the LDR target. The script still supplies the exposure scale (u_tone_map.z).
    vec3 outColor = hdr / (hdr + 0.25);
    if (u_tone_map.w == 1.0) {
        if (c.a == 0.0) outColor = vec3(0.0);
        else outColor *= c.a * u_glow_alpha;
    } else if (u_tone_map.w == 0.5) {
        if (c.a != 0.0) outColor *= (1.0 + c.a * u_glow_alpha);
    }
    gl_FragColor = vec4(outColor, c.a);
}
)GLSL";
    return source;
}

const std::string& copyFragment() {    // Translated from sushi-engine copy.wgsl.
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
