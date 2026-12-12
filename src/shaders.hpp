#pragma once

#include <string>

namespace sushi::shaders {

// All shaders are strict GLSL #version 120, OpenGL 2.1 compatible:
// attribute/varying, gl_FragColor, texture2D; no GLSL 3.3 features.
// Sushi data uses D3D-style clockwise front faces; caller sets glFrontFace(GL_CW).

inline std::string maxBonesDefine(int maxBones) { return "#define MAX_BONES " + std::to_string(maxBones); }

// Shared skinning snippet (SiSkinning.shl port).
inline const char* kSkinning = R"GLSL(
vec4 skinPoint(vec4 p, float w, int idx) {
    if (w == 0.0) return vec4(0.0);
    return w * (u_bones[idx] * p - p);
}
vec3 skinNormal(vec3 n, float w, int idx) {
    if (w == 0.0) return vec3(0.0);
    return w * (mat3(u_bones[idx][0].xyz, u_bones[idx][1].xyz, u_bones[idx][2].xyz) * n);
}
)GLSL";

inline std::string sceneVertex(int maxBones) {
    return std::string("#version 120\n") + maxBonesDefine(maxBones) + R"GLSL(

attribute vec3 a_position;
attribute vec3 a_normal;
attribute vec2 a_texcoord;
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
varying vec3 v_normal;
varying vec3 v_world_pos;
varying vec3 v_tangent;
varying vec3 v_binormal;
varying vec4 v_color;
varying vec4 v_shadow_coord;

vec4 skinPoint(vec4 p, float w, int idx) {
    if (w == 0.0) return vec4(0.0);
    return w * (u_bones[idx] * p - p);
}
vec3 skinNormal(vec3 n, float w, int idx) {
    if (w == 0.0) return vec3(0.0);
    return w * (mat3(u_bones[idx][0].xyz, u_bones[idx][1].xyz, u_bones[idx][2].xyz) * n);
}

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
    mat3 normal_mat = mat3(u_model[0].xyz, u_model[1].xyz, u_model[2].xyz);
    v_normal = normal_mat * local_normal;
    v_tangent = normal_mat * local_tangent;
    v_binormal = normal_mat * local_binormal;
    v_world_pos = world_pos.xyz;
    v_color = a_color;
    v_shadow_coord = u_shadow_matrix * world_pos;
}
)GLSL";
}

inline const char* kSceneFragment = R"GLSL(
#version 120

uniform sampler2D u_base;
uniform sampler2D u_shadow;
uniform sampler2D u_lightmap;
uniform sampler2D u_bump;
uniform samplerCube u_cube;
uniform int   u_lightmap_set;
uniform int   u_bump_set;
uniform int   u_cube_set;
uniform float u_bump_scale;
uniform int   u_bump_xy_scale;
uniform vec3 u_base_color;
uniform vec3 u_ambient;
uniform vec3 u_light_dir;    // normalized direction light shines (world space)
uniform vec3 u_light_color;  // premultiplied intensity
uniform vec3 u_light_pos;    // light position (world space)
uniform int   u_light_positional;   // point/spot light vs directional
uniform int   u_light_spot;         // spotlight cone
uniform float u_light_cone;         // full cone angle in degrees
uniform float u_light_inner;        // inner cone angle in degrees
uniform float u_light_range;        // attenuation range (0/negative = none)
uniform vec3 u_specular_color;
uniform vec3 u_camera_pos;
uniform vec3 u_emissive;
uniform float u_shininess;
uniform int   u_texture_set;
uniform int   u_shadow_enabled;
uniform float u_opacity;
uniform int   u_shader_mode;   // ShaderMode exact backport selector

// Keep in sync with sushi::ShaderMode.
#define SUSHI_SHADER_GENERIC 0
#define SUSHI_SHADER_SOLID_COLOR 1
#define SUSHI_SHADER_FULL_BRIGHT 2
#define SUSHI_SHADER_GAS_SIGN_FULL_BRIGHT 3
#define SUSHI_SHADER_UNLIT_TEXTURE 4
#define SUSHI_SHADER_LIGHTMAP_ONLY 5
#define SUSHI_SHADER_UNLIT_ADD 6

varying vec2 v_texcoord;
varying vec3 v_normal;
varying vec3 v_world_pos;
varying vec3 v_tangent;
varying vec3 v_binormal;
varying vec4 v_color;
varying vec4 v_shadow_coord;

float shadowFactor(vec4 sc) {
    if (u_shadow_enabled == 0) return 1.0;
    if (sc.w == 0.0) return 1.0;
    vec3 p = sc.xyz / sc.w;
    vec2 uv = p.xy * 0.5 + 0.5;
    float depth = p.z * 0.5 + 0.5;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) return 1.0;
    if (depth > 1.0 || depth < 0.0) return 1.0;
    float stored = texture2D(u_shadow, uv).r;
    float bias = 0.0015;
    if (stored + bias < depth) return 0.35;   // shadowed (not full black; readable)
    return 1.0;
}

vec2 sushiUv() {
    // Sushi/D3D textures start at top-left; OpenGL samples from bottom-left.
    return vec2(v_texcoord.x, 1.0 - v_texcoord.y);
}

void main() {
    // ===================== faithful shader-specific backports =====================
    vec2 earlyUv = sushiUv();

    if (u_shader_mode == SUSHI_SHADER_SOLID_COLOR) {
        // Rhino/oSolidColorSk.ssh NormalFastRT0 `o.rgb = vColor`.
        // Original also writes DOF output alpha; rendering output here is opaque.
        gl_FragColor = vec4(u_base_color, 1.0);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_FULL_BRIGHT) {
        // ToyShop/oBaseFullBrightSk.ssh Normal*:
        // `o.rgb = ToneMapHDRColor(cBase * 2.0); o.a = fGlowAmount`.
        // iHDR `ToneMapHDRColor(cIn) = cIn * 0.25` => `cBase * 0.5`.
        vec3 cBase = texture2D(u_base, earlyUv).rgb;
        gl_FragColor = vec4(cBase * 0.5, u_opacity);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_GAS_SIGN_FULL_BRIGHT) {
        // ToyShop/oGasSignAnimFullBrightSk.ssh Normal*:
        // attenuate `cBase`, then `ToneMapHDRColor(cBase); o.a=fGlowAmount`.
        float glow = u_opacity;
        vec3 cBase = texture2D(u_base, earlyUv).rgb;
        cBase *= (1.0 - 0.5 * glow);
        gl_FragColor = vec4(cBase * 0.25, glow);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_UNLIT_TEXTURE) {
        // Rhino/oSkyDomeDOF.ssh Normal*: unlit base image.
        vec3 cLight = texture2D(u_base, earlyUv).rgb;
        gl_FragColor = vec4(cLight, 1.0);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_LIGHTMAP_ONLY) {
        // sLightmapDOF.ssh NormalFastRT0 / oLightmapSkDOF.ssh NormalFastRT*:
        // output lightmap only, no base, FastRT, specular, or depth blur.
        vec3 cLight = u_lightmap_set == 1 ? texture2D(u_lightmap, earlyUv).rgb
                                          : texture2D(u_base, earlyUv).rgb;
        gl_FragColor = vec4(cLight, u_opacity);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_UNLIT_ADD) {
        // sLightRod.ssh NormalFastRT0: `o.rgb = incandescent + cBase`.
        vec3 incandescent = texture2D(u_base, earlyUv).rgb;
        gl_FragColor = vec4(incandescent + u_base_color, u_opacity);
        return;
    }

    vec3 n = normalize(v_normal);
    if (u_bump_set == 1) {
        // tangent-space normal map (`SiComputeNormalATI2N`-style), V flip for OpenGL
        vec2 buv = vec2(v_texcoord.x, 1.0 - v_texcoord.y);
        vec2 bxy = texture2D(u_bump, buv).xy * 2.0 - 1.0;
        float bz = sqrt(max(0.0, 1.0 - dot(bxy, bxy)));
        float bscale = u_bump_scale;
        vec3 tn;
        if (u_bump_xy_scale == 1) {
            // Original `SiComputeNormalATI2Nxy(v, xyscale)`:
            // v=2*v-1; z=sqrt(1-dot(v.xy,v.xy)); v.xy*=xyscale; normalize.
            tn = normalize(vec3(bxy * bscale, bz));
        } else {
            // Original `SiComputeNormalATI2N(v, zscale)`:
            // v=2*v-1; z=sqrt(1-dot(v.xy,v.xy)); z*=zscale; normalize.
            tn = normalize(vec3(bxy, bz * bscale));
        }
        vec3 T = length(v_tangent) > 0.0001 ? normalize(v_tangent) : vec3(1.0, 0.0, 0.0);
        vec3 B = length(v_binormal) > 0.0001 ? normalize(v_binormal) : vec3(0.0, 1.0, 0.0);
        n = normalize(T * tn.x + B * tn.y + n * tn.z);
    }
    // two-sided lighting in simplified renderer (no winding-sensitive flip)
    // light direction toward the light source
    vec3 l;
    float spot = 1.0;
    float attenuation = 1.0;
    if (u_light_positional == 1) {
        vec3 toLight = u_light_pos - v_world_pos;
        float dist = length(toLight);
        l = dist > 0.0001 ? toLight / dist : vec3(0.0, 1.0, 0.0);
        if (u_light_range > 0.0) attenuation = clamp(1.0 - dist / u_light_range, 0.0, 1.0);
        if (u_light_spot == 1) {
            // direction light shines; -l is direction from light to this point
            float spotDot = dot(normalize(u_light_dir), -l);
            float cosOuter = cos(radians(u_light_cone * 0.5));
            float cosInner = cos(radians(u_light_inner * 0.5));
            float denom = cosInner - cosOuter;
            spot = denom > 0.0001 ? clamp((spotDot - cosOuter) / denom, 0.0, 1.0) : (spotDot >= cosOuter ? 1.0 : 0.0);
        }
    } else l = normalize(-u_light_dir);
    float diff = max(dot(n, l), 0.0) * spot * attenuation;
    vec3 base = u_base_color * v_color.rgb;
    float alpha = u_opacity * v_color.a;
    if (u_texture_set == 1) {
        // Sushi/D3D textures start at top-left; OpenGL samples from bottom-left:
        // flip V. 
        vec2 uv = vec2(v_texcoord.x, 1.0 - v_texcoord.y);
        vec4 tex = texture2D(u_base, uv);
        base *= tex.rgb;
        alpha *= tex.a;
    }
    vec3 view_dir = normalize(u_camera_pos - v_world_pos);
    vec3 h = normalize(l + view_dir);
    float spec = 0.0;
    if (diff > 0.0) spec = pow(max(dot(n, h), 0.0), max(u_shininess, 1.0)) * spot * attenuation;
    float shadow = shadowFactor(v_shadow_coord);
    vec3 lit = u_ambient + (u_light_color * diff + u_specular_color * spec) * shadow;
    if (u_cube_set == 1) {
        // original `SiReflect`: normalize(2*dot(viewVec,n)*n - viewVec); sample cube map
        vec3 viewVec = normalize(u_camera_pos - v_world_pos);
        vec3 refl = normalize(2.0 * dot(viewVec, n) * n - viewVec);
        vec3 env = textureCube(u_cube, refl).rgb;
        lit += env * u_specular_color;   // simplified environment reflection; shader-specific Fresnel omitted
    }
    if (u_lightmap_set == 1) {
        vec2 lm_uv = vec2(v_texcoord.x, 1.0 - v_texcoord.y);
        vec3 lm = texture2D(u_lightmap, lm_uv).rgb;
        lit += lm;   // baked lightmap contribution in simplified renderer
    }
    gl_FragColor = vec4(base * lit + u_emissive, alpha);
}
)GLSL";

// Shadow pass: reuse sceneVertex with only shadow matrix output; render depth into color.
inline std::string shadowVertex(int maxBones) {
    // same skinning, output shadow-space position
    return std::string("#version 120\n") + maxBonesDefine(maxBones) + R"GLSL(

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
}

inline const char* kShadowFragment = R"GLSL(
#version 120
void main() {
    gl_FragColor = vec4(gl_FragCoord.z, 0.0, 0.0, 1.0);
}
)GLSL";

// Fullscreen helpers ----------------------------------------------------------
// GLSL 120 has no gl_VertexID; fullscreen quads are provided as geometry.
inline const char* kPresentVertex = R"GLSL(
#version 120
attribute vec2 a_pos;    // clip space
attribute vec2 a_uv;
varying vec2 v_uv;
void main() {
    gl_Position = vec4(a_pos, 0.0, 1.0);
    v_uv = a_uv;
}
)GLSL";

// Translated from sushi-engine present.wgsl `fs`: output opaque copy.
inline const char* kPresentFragment = R"GLSL(
#version 120
uniform sampler2D u_image;
varying vec2 v_uv;
void main() {
    vec3 c = texture2D(u_image, v_uv).rgb;
    gl_FragColor = vec4(c, 1.0);   // scene alpha holds shadow data; output always opaque
}
)GLSL";

// Translated from sushi-engine copy.wgsl.
inline const char* kCopyFragment = R"GLSL(
#version 120
uniform sampler2D u_source;
varying vec2 v_uv;
void main() {
    gl_FragColor = texture2D(u_source, v_uv);
}
)GLSL";

// Translated from sushi-engine overlay.wgsl.
inline const char* kOverlayVertex = R"GLSL(
#version 120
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

inline const char* kOverlayFragment = R"GLSL(
#version 120
uniform sampler2D u_image;
varying vec2 v_uv;
varying vec4 v_color;
void main() {
    gl_FragColor = texture2D(u_image, v_uv) * v_color;
}
)GLSL";

}  // namespace sushi::shaders
