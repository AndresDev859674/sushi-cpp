#include "shader_source.hpp"

#include "../includes/si_skinning.h"

namespace sushi::shaders {

std::string sceneVertex(int maxBones) {
    std::string source = SUSHI_GLSL_VERSION_120;
    source += maxBonesDefine(maxBones);
    source += R"GLSL(

attribute vec3 a_position;
attribute vec3 a_normal;
attribute vec2 a_texcoord;
attribute vec2 a_texcoord1;
attribute vec4 a_blendweight;
attribute vec4 a_blendindices;
attribute vec4 a_color;
attribute vec3 a_tangent;
attribute vec3 a_binormal;

uniform mat4 u_mvp;
uniform mat4 u_model;
uniform mat4 u_bones[MAX_BONES];
uniform int  u_skinned;
uniform mat4 u_shadow_matrix;
uniform int  u_shadow_enabled;

varying vec2 v_texcoord;
varying vec2 v_texcoord1;
varying vec3 v_normal;
varying vec3 v_world_pos;
varying vec3 v_tangent;
varying vec3 v_binormal;
varying vec4 v_color;
varying vec4 v_shadow_coord;

)GLSL";
    source += sushi_si_skinning_snippet();
    source += R"GLSL(
void main() {
    vec4 local_pos = vec4(a_position, 1.0);
    vec3 local_normal = a_normal;
    vec3 local_tangent = a_tangent;
    vec3 local_binormal = a_binormal;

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

        vec3 accum_n = vec3(0.0);
        accum_n += skinNormal(local_normal, a_blendweight.x, i0);
        accum_n += skinNormal(local_normal, a_blendweight.y, i1);
        accum_n += skinNormal(local_normal, a_blendweight.z, i2);
        accum_n += skinNormal(local_normal, a_blendweight.w, i3);
        if (length(accum_n) > 0.0001) local_normal = accum_n;
        vec3 accum_t = vec3(0.0);
        accum_t += skinNormal(local_tangent, a_blendweight.x, i0);
        accum_t += skinNormal(local_tangent, a_blendweight.y, i1);
        accum_t += skinNormal(local_tangent, a_blendweight.z, i2);
        accum_t += skinNormal(local_tangent, a_blendweight.w, i3);
        if (length(accum_t) > 0.0001) local_tangent = accum_t;
        vec3 accum_b = vec3(0.0);
        accum_b += skinNormal(local_binormal, a_blendweight.x, i0);
        accum_b += skinNormal(local_binormal, a_blendweight.y, i1);
        accum_b += skinNormal(local_binormal, a_blendweight.z, i2);
        accum_b += skinNormal(local_binormal, a_blendweight.w, i3);
        if (length(accum_b) > 0.0001) local_binormal = accum_b;
    }

    vec4 world_pos = u_model * local_pos;
    gl_Position = u_mvp * local_pos;
    // u_mvp = viewProj * u_model for plain meshes; skinning happens in object space first
    v_texcoord = a_texcoord;
    v_texcoord1 = a_texcoord1;
    mat3 normal_mat = mat3(u_model[0].xyz, u_model[1].xyz, u_model[2].xyz);
    v_normal = normal_mat * local_normal;
    v_tangent = normal_mat * local_tangent;
    v_binormal = normal_mat * local_binormal;
    v_world_pos = world_pos.xyz;
    v_color = a_color;
    v_shadow_coord = u_shadow_matrix * world_pos;
}
)GLSL";
    return source;
}

}  // namespace sushi::shaders
