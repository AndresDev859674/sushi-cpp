#include "shader_source.hpp"

#include "../demos/legacy/mode_fragments.hpp"
#include "../includes/si_math.h"
#include "../registry/shader_mode_glsl.h"

namespace sushi::shaders {

namespace {

const char* kSceneFragmentUniforms = R"GLSL(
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
)GLSL";

const char* kSceneFragmentVaryings = R"GLSL(
varying vec2 v_texcoord;
varying vec3 v_normal;
varying vec3 v_world_pos;
varying vec3 v_tangent;
varying vec3 v_binormal;
varying vec4 v_color;
varying vec4 v_shadow_coord;
)GLSL";

const char* kSceneFragmentMain = R"GLSL(
void main() {
    // ===================== faithful shader-specific backports =====================
    vec2 earlyUv = sushiUv();

    if (u_shader_mode == SUSHI_SHADER_SOLID_COLOR) { gl_FragColor = sushiShadeSolidColor(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_FULL_BRIGHT) { gl_FragColor = sushiShadeFullBright(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_GAS_SIGN_FULL_BRIGHT) { gl_FragColor = sushiShadeGasSignFullBright(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_UNLIT_TEXTURE) { gl_FragColor = sushiShadeUnlitTexture(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_LIGHTMAP_ONLY) { gl_FragColor = sushiShadeLightmapOnly(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_LIGHTMAP_BASE) { gl_FragColor = sushiShadeLightmapBase(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_LIGHTMAP_ILLUMINATE) { gl_FragColor = sushiShadeLightmapIlluminate(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_LIGHTMAP_ENV) { gl_FragColor = sushiShadeLightmapEnv(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_ENV_GLASS) { gl_FragColor = sushiShadeEnvGlass(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_COLOR_VERTEX) { gl_FragColor = sushiShadeColorVertex(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_LIGHT_CONE) { gl_FragColor = sushiShadeLightCone(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_LIGHT_CONE_ANGLED) { gl_FragColor = sushiShadeLightConeAngled(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_LAMP_FLARE) { gl_FragColor = sushiShadeLampFlare(earlyUv, 1.0); return; }
    if (u_shader_mode == SUSHI_SHADER_LAMP_FLARE_STREET) { gl_FragColor = sushiShadeLampFlare(earlyUv, 0.5); return; }
    if (u_shader_mode == SUSHI_SHADER_LAMP_BULB) { gl_FragColor = sushiShadeLampBulb(earlyUv); return; }
    if (u_shader_mode == SUSHI_SHADER_FLOOR_REFLECTION) { gl_FragColor = sushiShadePlanarReflection(earlyUv, false); return; }
    if (u_shader_mode == SUSHI_SHADER_TABLE_REFLECTION) { gl_FragColor = sushiShadePlanarReflection(earlyUv, true); return; }
    if (u_shader_mode == SUSHI_SHADER_UNLIT_ADD) { gl_FragColor = sushiShadeUnlitAdd(earlyUv); return; }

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

}  // namespace

const std::string& sceneFragment() {
    static const std::string source = [] {
        std::string s = SUSHI_GLSL_VERSION_120;
        s += kSceneFragmentUniforms;
        s += sushi_shader_mode_defines();
        s += kSceneFragmentVaryings;
        s += sushi_si_math_snippet();
        s += legacy::solidColorFragment();
        s += legacy::fullBrightFragment();
        s += legacy::gasSignFullBrightFragment();
        s += legacy::unlitTextureFragment();
        s += legacy::lightmapOnlyFragment();
        s += legacy::lightmapBaseFragment();
        s += legacy::lightmapIlluminateFragment();
        s += legacy::lightmapEnvFragment();
        s += legacy::envGlassFragment();
        s += legacy::colorVertexFragment();
        s += legacy::lightConeFragment();
        s += legacy::lightConeAngledFragment();
        s += legacy::lampFlareFragment();
        s += legacy::lampBulbFragment();
        s += legacy::planarReflectionFragment();
        s += legacy::unlitAddFragment();
        s += kSceneFragmentMain;
        return s;
    }();
    return source;
}

}  // namespace sushi::shaders
