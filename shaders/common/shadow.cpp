#include "shader_source.hpp"

namespace sushi::shaders {

std::string shadowVertex(int maxBones) {
    std::string source = SUSHI_GLSL_VERSION_120;
    source += maxBonesDefine(maxBones);
    source += R"GLSL(

attribute vec3 a_position;
attribute vec4 a_blendweight;
attribute vec4 a_blendindices;

uniform mat4 u_shadow_mvp;   // lightViewProj * model
uniform mat4 u_bones[MAX_BONES];
uniform int  u_skinned;

vec4 skinPoint(vec4 p, float w, int idx) {
    if (w == 0.0) return vec4(0.0);
    return w * (u_bones[idx] * p - p);
}

void main() {
    vec4 local_pos = vec4(a_position, 1.0);
    if (u_skinned == 1) {
        int i0 = clamp(int(a_blendindices.x + 0.5), 0, MAX_BONES - 1);
        int i1 = clamp(int(a_blendindices.y + 0.5), 0, MAX_BONES - 1);
        int i2 = clamp(int(a_blendindices.z + 0.5), 0, MAX_BONES - 1);
        int i3 = clamp(int(a_blendindices.w + 0.5), 0, MAX_BONES - 1);
        vec4 accum = vec4(0.0);
        accum += skinPoint(local_pos, a_blendweight.x, i0);
        accum += skinPoint(local_pos, a_blendweight.y, i1);
        accum += skinPoint(local_pos, a_blendweight.z, i2);
        accum += skinPoint(local_pos, a_blendweight.w, i3);
        local_pos = local_pos + accum;
    }
    gl_Position = u_shadow_mvp * local_pos;
}
)GLSL";
    return source;
}

const std::string& shadowFragment() {
    static const std::string source = R"GLSL(#version 120
void main() {
    gl_FragColor = vec4(gl_FragCoord.z, 0.0, 0.0, 1.0);
}
)GLSL";
    return source;
}

}  // namespace sushi::shaders
