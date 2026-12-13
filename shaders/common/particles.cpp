#include "shader_source.hpp"

#include "../includes/si_obj_amb_light.h"

namespace sushi::shaders {

const std::string& splashParticleVertex() {
    // `ToyShop/pBBVerticalSplashLit_ObjAmb.ssh` (and Additive variant) translated to
    // GLSL120. Stream inputs match `particle_vertices`: PsPosition, PsColor,
    // PsTimeAndSize, PsTexFrameAndID, PsTexCoord.
    static const std::string source = std::string(SUSHI_GLSL_VERSION_120) + R"GLSL(
attribute vec3 a_position;
attribute vec4 a_color;
attribute vec2 a_texcoord;
attribute float a_size;
attribute float a_texframe;

uniform mat4 u_view;
uniform mat4 u_projection;
uniform vec4 u_tex_tile;
uniform vec3 u_cam_pos;
uniform vec3 u_ambient_light;
uniform float u_back_strength;
uniform float u_back_exp;
uniform int u_amb_count;
uniform vec4 u_amb_pos[3];
uniform vec4 u_amb_color[3];
uniform vec4 u_amb_dir[3];
uniform vec4 u_amb_cone[3];   // x=cosOuter, y=cosInner, z=dropoff

varying vec4 v_color;
varying vec4 v_tex_coords;
varying float v_tex_lerp;
varying vec3 v_world_pos;
varying vec2 v_overhead;
varying vec3 v_obj_amb_light;

void computeTexCoords(float animFrame, vec2 uv, out vec4 texCoords, out float texLerp) {
    animFrame *= (u_tex_tile.x * u_tex_tile.y - 1.0);
    vec2 animFrameInt = vec2(floor(animFrame));
    animFrameInt.y = animFrameInt.x + 1.0;
    texLerp = fract(animFrame);
    texCoords.xz = mod(animFrameInt, u_tex_tile.xx);
    texCoords.yw = animFrameInt / u_tex_tile.xx;
    texCoords = floor(texCoords + uv.xyxy) / u_tex_tile.xyxy;
}

)GLSL" + sushi_si_obj_amb_light_snippet() + R"GLSL(
void main() {
    vec3 particlePosW = a_position;
    v_world_pos = particlePosW;
    vec4 viewPos = u_view * vec4(a_position, 1.0);
    // Original: clip.xy += size*2*(uv-(.5,1))*billboardScale*(color.r,1);
    // billboardScale is the projection's x/y scale, so this equals a view-space
    // billboard offset before projection.
    viewPos.xy += vec2(a_size * 2.0 * (a_texcoord.x - 0.5) * a_color.r,
                       a_size * 2.0 * (a_texcoord.y - 1.0));
    gl_Position = u_projection * viewPos;
    v_color = a_color;

    vec2 flipped = a_texcoord;
    flipped.y = 1.0 - flipped.y;
    if (a_color.g > 0.5) flipped.x = 1.0 - flipped.x;
    computeTexCoords(a_texframe, flipped, v_tex_coords, v_tex_lerp);

    v_overhead = (particlePosW.xz * vec2(0.000125, -0.000125)) + vec2(0.32625, 0.900659);

    vec3 viewWS = normalize(u_cam_pos - particlePosW);
    v_obj_amb_light = siObjAmbLight(particlePosW, viewWS);
}
)GLSL";
    return source;
}

const std::string& splashParticleFragment() {
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_base;
uniform sampler2D u_lightmap;
uniform float u_lightmap_strength;
uniform float u_lightning_strength;

varying vec4 v_color;
varying vec4 v_tex_coords;
varying float v_tex_lerp;
varying vec3 v_world_pos;
varying vec2 v_overhead;
varying vec3 v_obj_amb_light;

void main() {
    float a0 = texture2D(u_base, v_tex_coords.xy).r;
    float a1 = texture2D(u_base, v_tex_coords.zw).r;
    vec4 outputColor = vec4(mix(a0, a1, v_tex_lerp));
    outputColor.a -= 0.4 * v_color.g;

    vec3 lightMap = texture2D(u_lightmap, vec2(v_overhead.x, 1.0 - v_overhead.y)).rgb;
    outputColor.rgb *= v_obj_amb_light + u_lightmap_strength * lightMap;
    float lightning = 0.0;   // `iLightningOver` render target is not available yet
    outputColor.rgb += u_lightning_strength * lightning;

    gl_FragColor = vec4(outputColor.rgb * 0.25, outputColor.a * (1.0 - lightning * 0.5));
}
)GLSL";
    return source;
}

const std::string& dropletParticleVertex() {
    // `ToyShop/pBBDropletsBumpSpecEnvMap.ssh` translated to GLSL120.
    static const std::string source = R"GLSL(#version 120
attribute vec3 a_position;
attribute vec2 a_texcoord;
attribute vec4 a_color;
attribute float a_size;
attribute vec3 a_velocity;

uniform mat4 u_view;
uniform mat4 u_projection;
uniform vec3 u_cam_pos;

varying vec2 v_uv;
varying vec3 v_tangent;
varying vec3 v_binormal;
varying vec3 v_normal;
varying vec3 v_view_w;

void main() {
    // Original stretches along the velocity and offsets the top vertices.
    vec3 stretch = 0.05 * a_velocity;
    vec3 posW = a_position - stretch * a_texcoord.y;
    vec4 viewPos = u_view * vec4(posW, 1.0);
    viewPos.xy += a_size * 2.0 * (a_texcoord - vec2(0.5, 0.5));
    gl_Position = u_projection * viewPos;

    v_uv = a_texcoord;
    // Original transposes the view basis into tangent space in the shader.
    v_tangent = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
    v_binormal = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
    v_normal = vec3(u_view[0][2], u_view[1][2], u_view[2][2]);
    v_view_w = u_cam_pos - posW;
}
)GLSL";
    return source;
}

const std::string& dropletParticleFragment() {
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_mask;
uniform sampler2D u_bump;
uniform samplerCube u_env;
uniform int u_env_set;
uniform float u_bump_scale;
uniform float u_edge_strength;
uniform float u_edge_bias;
uniform float u_reflection_scale;
uniform float u_refraction_scale;
uniform float u_air_ir;
uniform float u_water_ir;

varying vec2 v_uv;
varying vec3 v_tangent;
varying vec3 v_binormal;
varying vec3 v_normal;
varying vec3 v_view_w;

vec3 transmissionDirection(float fromIR, float toIR, vec3 incoming, vec3 normal) {
    float eta = fromIR / toIR;
    float c1 = -dot(incoming, normal);
    float cs2 = 1.0 - eta * eta * (1.0 - c1 * c1);
    vec3 v = eta * incoming + (eta * c1 - sqrt(max(cs2, 0.0))) * normal;
    return cs2 < 0.0 ? vec3(0.0) : v;
}

void main() {
    float opacity = texture2D(u_mask, v_uv).r;
    vec3 normalTS = texture2D(u_bump, v_uv).xyz;
    normalTS.xy = normalTS.xy * 2.0 - 1.0;
    normalTS.z = sqrt(max(0.0, 1.0 - dot(normalTS.xy, normalTS.xy)));
    normalTS.xy *= u_bump_scale;
    normalTS = normalize(normalTS);

    mat3 tangentToWorld = mat3(normalize(v_tangent), normalize(v_binormal), normalize(v_normal));
    vec3 normalW = normalize(tangentToWorld * normalTS);
    vec3 viewW = normalize(v_view_w);
    vec3 reflectionW = normalize(2.0 * dot(viewW, normalW) * normalW - viewW);

    vec3 reflection = u_env_set == 1 ? textureCube(u_env, reflectionW).rgb : vec3(0.0);
    float fresnel = pow(1.0 - clamp(dot(normalW, viewW), 0.0, 1.0), 4.0) * 0.95 + 0.05;
    vec3 refractW = transmissionDirection(u_air_ir, u_water_ir, viewW, normalW);
    vec3 refraction = u_env_set == 1 ? textureCube(u_env, refractW).rgb : vec3(0.0);

    vec3 result = reflection * fresnel * u_reflection_scale + refraction * (1.0 - fresnel * u_refraction_scale);
    float distAtten = smoothstep(50.0, 200.0, length(v_view_w));
    gl_FragColor = vec4(result * 0.25, distAtten * opacity * (u_edge_strength * fresnel + u_edge_bias));
}
)GLSL";
    return source;
}

const std::string& particleVertex() {
    // Particle billboards (`Ps*` streams simplified to the values the simulation keeps).
    static const std::string source = R"GLSL(#version 120
attribute vec3 a_position;
attribute vec2 a_texcoord;   // billboard corner 0..1
attribute vec4 a_color;
attribute float a_size;
attribute float a_texframe;

uniform mat4 u_view;
uniform mat4 u_projection;
uniform vec2 u_tile;
uniform int  u_mode;

varying vec2 v_uv;
varying vec4 v_uv2;
varying float v_tex_lerp;
varying vec4 v_color;
varying float v_texframe;

void main() {
    vec4 view_pos = u_view * vec4(a_position, 1.0);
    view_pos.xy += (a_texcoord * 2.0 - 1.0) * a_size;
    gl_Position = u_projection * view_pos;
    v_uv = a_texcoord;
    v_color = a_color;
    v_texframe = a_texframe;
    if (u_mode == 1) {
        // pBBTexAnimTranslucent computeTexCoords
        float animFrame = a_texframe * (u_tile.x * u_tile.y - 1.0);
        vec2 frameInt = vec2(floor(animFrame));
        frameInt.y = frameInt.x + 1.0;
        v_tex_lerp = fract(animFrame);
        vec4 tc;
        tc.xz = mod(frameInt, u_tile.xx);
        tc.yw = frameInt / u_tile.xx;
        v_uv2 = floor(tc + a_texcoord.xyxy) / u_tile.xyxy;
    } else {
        v_uv2 = vec4(a_texcoord, a_texcoord);
        v_tex_lerp = 0.0;
    }
}
)GLSL";
    return source;
}

const std::string& particleFragment() {
    static const std::string source = R"GLSL(#version 120
uniform sampler2D u_color;
uniform sampler2D u_mask;
uniform vec2 u_tile;
uniform int  u_color_set;
uniform int  u_mask_set;
uniform int  u_mode;

varying vec2 v_uv;
varying vec4 v_uv2;
varying float v_tex_lerp;
varying vec4 v_color;
varying float v_texframe;

void main() {
    if (u_mode == 1) {
        // pBBTexAnimTranslucent: color * lerp(two animation frames), tone mapped.
        vec4 c0 = texture2D(u_color, v_uv2.xy);
        vec4 c1 = texture2D(u_color, v_uv2.zw);
        vec4 cColor = v_color * mix(c0, c1, v_tex_lerp);
        gl_FragColor = vec4(cColor.rgb * 0.25, cColor.a);
        if (gl_FragColor.a < 0.004) discard;
        return;
    }
    vec2 uv = v_uv;
    if (u_color_set == 1 || u_mask_set == 1) {
        float frame = floor(v_texframe + 0.5);
        vec2 cell = vec2(mod(frame, u_tile.x), floor(frame / u_tile.x));
        uv = (v_uv + cell) / u_tile;
    }
    vec4 c = u_color_set == 1 ? texture2D(u_color, uv) : vec4(1.0);
    float a = u_mask_set == 1 ? texture2D(u_mask, uv).r : c.a;
    vec3 rgb = (u_mask_set == 1 && u_color_set == 0) ? v_color.rgb : c.rgb * v_color.rgb;
    gl_FragColor = vec4(rgb, a * v_color.a);
    if (gl_FragColor.a < 0.004) discard;
}
)GLSL";
    return source;
}

}  // namespace sushi::shaders
