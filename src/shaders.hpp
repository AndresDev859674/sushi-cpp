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
uniform sampler2D u_reflection;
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
uniform int   u_reflection_set;
uniform float u_reflection_strength;
uniform vec3  u_reflection_tint;
uniform vec2  u_resolution;
uniform int   u_shader_mode;   // ShaderMode exact backport selector
uniform float u_time;

// Keep in sync with sushi::ShaderMode.
#define SUSHI_SHADER_GENERIC 0
#define SUSHI_SHADER_SOLID_COLOR 1
#define SUSHI_SHADER_FULL_BRIGHT 2
#define SUSHI_SHADER_GAS_SIGN_FULL_BRIGHT 3
#define SUSHI_SHADER_UNLIT_TEXTURE 4
#define SUSHI_SHADER_LIGHTMAP_ONLY 5
#define SUSHI_SHADER_UNLIT_ADD 6
#define SUSHI_SHADER_LIGHTMAP_BASE 7
#define SUSHI_SHADER_LIGHTMAP_ILLUMINATE 8
#define SUSHI_SHADER_LIGHTMAP_ENV 9
#define SUSHI_SHADER_ENV_GLASS 10
#define SUSHI_SHADER_COLOR_VERTEX 11
#define SUSHI_SHADER_FLOOR_REFLECTION 12
#define SUSHI_SHADER_TABLE_REFLECTION 13
#define SUSHI_SHADER_LAMP_FLARE 14
#define SUSHI_SHADER_LAMP_FLARE_STREET 15
#define SUSHI_SHADER_LAMP_BULB 16
#define SUSHI_SHADER_LIGHT_CONE 17
#define SUSHI_SHADER_LIGHT_CONE_ANGLED 18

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
    if (u_shader_mode == SUSHI_SHADER_LIGHTMAP_BASE) {
        // sBaseLightmapDOF / oBaseLightmapSkDOF Normal*: base * lightmap.
        vec3 cBase = texture2D(u_base, earlyUv).rgb;
        vec3 cLight = u_lightmap_set == 1 ? texture2D(u_lightmap, earlyUv).rgb : cBase;
        gl_FragColor = vec4(cBase * cLight, 1.0);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_LIGHTMAP_ILLUMINATE) {
        // sBaseLightmapIlluminateDOF NormalFastRT0:
        // illuminate(fc, bc) = bc * lerp(2*fc, 1, dot(0.3,0.59,0.11; fc)).
        vec3 cBase = texture2D(u_base, earlyUv).rgb;
        vec3 fc = u_lightmap_set == 1 ? texture2D(u_lightmap, earlyUv).rgb : cBase;
        float fa = dot(vec3(0.3, 0.59, 0.11), fc);
        gl_FragColor = vec4(cBase * mix(2.0 * fc, vec3(1.0), fa), 1.0);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_LIGHTMAP_ENV) {
        // sBaseLightmapMetalDOF NormalFastRT0: cLight + lerp(0.5, 1, specular) * cEnv.
        // Specular from the strand lighting is not ported; use the low 0.5 end.
        vec3 cLight = u_lightmap_set == 1 ? texture2D(u_lightmap, earlyUv).rgb : texture2D(u_base, earlyUv).rgb;
        vec3 n = normalize(v_normal);
        vec3 viewDir = normalize(u_camera_pos - v_world_pos);
        vec3 refl = normalize(2.0 * dot(viewDir, n) * n - viewDir);
        vec3 env = u_cube_set == 1 ? textureCube(u_cube, refl).rgb : vec3(0.0);
        gl_FragColor = vec4(cLight + 0.5 * env, 1.0);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_ENV_GLASS) {
        // sChandelierGlass / env-glass approximation: incandescent + fresnel env.
        vec4 incandescent = u_texture_set == 1 ? texture2D(u_base, earlyUv) : vec4(u_base_color, 1.0);
        vec3 n = normalize(v_normal);
        vec3 viewDir = normalize(u_camera_pos - v_world_pos);
        vec3 refl = normalize(2.0 * dot(viewDir, n) * n - viewDir);
        vec3 env = u_cube_set == 1 ? textureCube(u_cube, refl).rgb : vec3(0.15, 0.18, 0.22);
        float ndv = clamp(dot(n, viewDir), 0.0, 1.0);
        float fresnel = pow(1.0 - ndv, 4.0) * 0.95 + 0.05;
        float alpha = u_texture_set == 1 ? (0.5 * incandescent.a) : clamp(0.15 + fresnel * 0.55, 0.1, 0.85);
        gl_FragColor = vec4(incandescent.rgb + 2.0 * fresnel * env, alpha);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_COLOR_VERTEX) {
        // sColorDOF NormalFastRT0: o.rgb = baseColor (COLOR1). Only COLOR0 is
        // carried today, so this is the closest available interpolated color.
        gl_FragColor = vec4(v_color.rgb, 1.0);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_LIGHT_CONE || u_shader_mode == SUSHI_SHADER_LIGHT_CONE_ANGLED) {
        // ToyShop oLightConeSk / oLightConeAngledSk: additive volumetric cone.
        // Base texture is packed noise (RGB). Alpha from fresnel edge fade * distance
        // attenuation * scrolling noise. ToneMapHDRColor(x)=x*0.25.
        vec3 n = normalize(v_normal);
        vec3 V = normalize(u_camera_pos - v_world_pos);
        float ndv = abs(dot(n, V));
        float fresnelFade = pow(clamp(ndv, 0.0, 1.0), 2.0);
        float atten = (u_shader_mode == SUSHI_SHADER_LIGHT_CONE) ? (v_texcoord.y * v_texcoord.y) : pow(clamp(v_texcoord.y, 0.0, 1.0), 0.7);
        if (u_shader_mode == SUSHI_SHADER_LIGHT_CONE) {
            vec2 uv1 = vec2(v_texcoord.x - u_time * 0.1, v_texcoord.y);
            vec2 uv2 = vec2(v_texcoord.x + u_time * 0.05, v_texcoord.y);
            vec3 n1 = u_texture_set == 1 ? texture2D(u_base, vec2(uv1.x, 1.0 - uv1.y)).rgb : vec3(0.5);
            vec3 n2 = u_texture_set == 1 ? texture2D(u_base, vec2(uv2.x, 1.0 - uv2.y)).rgb : vec3(0.5);
            float noise = n1.r * 0.35 + n2.g * 0.35;
            noise = ((1.0 / 0.9) * (noise - 0.1)) / 2.0;
            gl_FragColor = vec4(vec3(1.0), clamp(noise, 0.0, 1.0) * fresnelFade * atten);
        } else {
            vec2 s1 = vec2(2.0, 1.5) * v_texcoord; s1.x -= (u_time * 0.18);
            vec2 s2 = vec2(2.0, 2.0) * v_texcoord; s2.x += (u_time * 0.21);
            float sn = (u_texture_set == 1 ? texture2D(u_base, vec2(s1.x, 1.0 - s1.y)).r : 0.5)
                     + (u_texture_set == 1 ? texture2D(u_base, vec2(s2.x, 1.0 - s2.y)).g : 0.5);
            float noise = 0.10 * (sn - 0.1);
            gl_FragColor = vec4(vec3(0.5), clamp(noise, 0.0, 1.0) * fresnelFade * atten);
        }
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_LAMP_FLARE || u_shader_mode == SUSHI_SHADER_LAMP_FLARE_STREET) {
        // oLampLightFlareSk / oStreetLightFlareSk Normal*:
        // `o.rgb = ToneMapHDRColor(vColor * cFlare); o.a = cFlare.a` (street: *0.5).
        vec4 cFlare = texture2D(u_base, earlyUv);
        float a = cFlare.a * (u_shader_mode == SUSHI_SHADER_LAMP_FLARE_STREET ? 0.5 : 1.0);
        gl_FragColor = vec4(u_base_color * cFlare.rgb * 0.25, a);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_LAMP_BULB) {
        // oLampLightBulbSk Normal*: `o.rgb = 4.0 * cBaseColor; o.a = cBaseColor.a`.
        gl_FragColor = vec4(4.0 * u_base_color, u_opacity);
        return;
    }
    if (u_shader_mode == SUSHI_SHADER_FLOOR_REFLECTION || u_shader_mode == SUSHI_SHADER_TABLE_REFLECTION) {
        // Rhino/rFloor.ssh / rTable.ssh Normal*:
        // lightmap diffuse + Fresnel-weighted projected `tReflection`.
        // Multi-UV bump coordinates + rendered tLuminosity are not yet available;
        // use base UV and the available reflection target.
        vec3 cLight = texture2D(u_base, earlyUv).rgb;
        vec3 cBump = texture2D(u_bump, earlyUv).xyz;
        vec3 tn = normalize(vec3(cBump.xy * 2.0 - 1.0, sqrt(max(0.0, 1.0 - dot(cBump.xy * 2.0 - 1.0, cBump.xy * 2.0 - 1.0)))));
        vec3 n = normalize(v_normal);
        vec3 T = length(v_tangent) > 0.0001 ? normalize(v_tangent) : vec3(1.0, 0.0, 0.0);
        vec3 B = length(v_binormal) > 0.0001 ? normalize(v_binormal) : vec3(0.0, 1.0, 0.0);
        n = normalize(T * tn.x + B * tn.y + n * tn.z);
        vec3 viewDir = normalize(u_camera_pos - v_world_pos);
        float ndv = clamp(dot(n, viewDir), 0.0, 1.0);
        float fresnel = sqrt(pow(1.0 - ndv, 4.0) * 0.95 + 0.05);
        vec2 proj = gl_FragCoord.xy / max(u_resolution, vec2(1.0));
        proj.y = 1.0 - proj.y;
        proj += n.xy * u_reflection_strength;
        vec3 cReflect = u_reflection_set == 1 ? texture2D(u_reflection, proj).rgb : vec3(0.0);
        vec3 specular = cReflect * fresnel;
        vec3 rgb = cLight + specular;
        if (u_shader_mode == SUSHI_SHADER_TABLE_REFLECTION) rgb += u_reflection_tint;
        gl_FragColor = vec4(rgb, 1.0);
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
        vec2 bxy = texture2D(u_bump, earlyUv).xy * 2.0 - 1.0;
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
        vec3 lm = texture2D(u_lightmap, earlyUv).rgb;
        lit += lm;   // baked lightmap contribution in simplified renderer
    }
    gl_FragColor = vec4(base * lit + u_emissive, alpha);
}
)GLSL";

// `ToyShop/pBBVerticalSplashLit_ObjAmb.ssh` (and Additive variant) translated to
// GLSL120. Stream inputs match `particle_vertices`: PsPosition, PsColor,
// PsTimeAndSize, PsTexFrameAndID, PsTexCoord.
inline const char* kSplashParticleVertex = R"GLSL(
#version 120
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
    vec3 lightVecWS[3];
    for (int i = 0; i < 3; ++i) {
        vec3 L = u_amb_pos[i].xyz - particlePosW;
        float dist = length(L);
        lightVecWS[i] = dist > 1e-6 ? L / dist : vec3(0.0, 1.0, 0.0);
    }
    vec3 spec = vec3(0.0);
    for (int i = 0; i < 3; ++i) {
        if (i >= u_amb_count) break;
        float cosAngle = max(0.0, -dot(lightVecWS[i], normalize(u_amb_dir[i].xyz)));
        float spot = smoothstep(u_amb_cone[i].x, u_amb_cone[i].y, cosAngle);
        float atten = spot * pow(max(cosAngle, 1e-4), u_amb_cone[i].z);
        spec += u_amb_color[i].rgb * atten * pow(max(dot(-viewWS, lightVecWS[i]), 0.0), u_back_exp);
    }
    v_obj_amb_light = u_ambient_light + u_back_strength * spec;
}
)GLSL";

inline const char* kSplashParticleFragment = R"GLSL(
#version 120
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

// `ToyShop/pBBDropletsBumpSpecEnvMap.ssh` translated to GLSL120.
inline const char* kDropletParticleVertex = R"GLSL(
#version 120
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

inline const char* kDropletParticleFragment = R"GLSL(
#version 120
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

// Particle billboards (`Ps*` streams simplified to the values the simulation keeps).
inline const char* kParticleVertex = R"GLSL(
#version 120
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

inline const char* kParticleFragment = R"GLSL(
#version 120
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

// Glow/bloom helpers (bright pass, separable blur, composite). The original
// Sushi glow is per-object with `RenderGlow`; this is a global approximation.
inline const char* kBloomBrightFragment = R"GLSL(
#version 120
uniform sampler2D u_image;
varying vec2 v_uv;
void main() {
    vec4 c = texture2D(u_image, v_uv);
    float l = dot(c.rgb, vec3(0.3, 0.59, 0.11));
    float k = max(l - 0.55, 0.0) / max(l, 1e-4);
    gl_FragColor = vec4(c.rgb * k, 1.0);
}
)GLSL";

inline const char* kBloomBlurFragment = R"GLSL(
#version 120
uniform sampler2D u_image;
uniform vec2 u_texel;
varying vec2 v_uv;
void main() {
    vec3 c = texture2D(u_image, v_uv).rgb * 0.227027;
    c += (texture2D(u_image, v_uv + u_texel).rgb + texture2D(u_image, v_uv - u_texel).rgb) * 0.1945946;
    c += (texture2D(u_image, v_uv + u_texel * 2.0).rgb + texture2D(u_image, v_uv - u_texel * 2.0).rgb) * 0.1216216;
    c += (texture2D(u_image, v_uv + u_texel * 3.0).rgb + texture2D(u_image, v_uv - u_texel * 3.0).rgb) * 0.054054;
    c += (texture2D(u_image, v_uv + u_texel * 4.0).rgb + texture2D(u_image, v_uv - u_texel * 4.0).rgb) * 0.016216;
    gl_FragColor = vec4(c, 1.0);
}
)GLSL";

inline const char* kBloomCompositeFragment = R"GLSL(
#version 120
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
