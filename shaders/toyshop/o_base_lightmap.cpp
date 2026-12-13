#include "shader_modules.hpp"

namespace sushi::shaders::toyshop {

const char* baseLightMapFragment() {
    return R"GLSL(
vec4 sushiShadeToyShopBase(vec2 uv) {
    // Shaders/ToyShop/oBaseBumpSpecClipLightMapSk.ssh (and the
    // oBase*LightMap*.ssh family) pixel shader:
    //   cOut = base * (diffuse + lightmap * normal.z) + specular
    //   final = fog(cOut); output = ToneMapHDRColor(final)
    // Known limitations: only UV(Base) is carried, so the lightmap samples
    // the base coordinate instead of UV(Opacity); the gloss/specular map is
    // approximated from the bump normal.
    vec3 cBase = texture2D(u_base, uv).rgb;
    vec3 n = tsComputeBumpNormal(uv);
    vec3 cLightMap = u_lightmap_set == 1 ? tsDecode1010102HDR(texture2D(u_lightmap, vec2(v_texcoord1.x, 1.0 - v_texcoord1.y))) : u_ambient;

    vec3 viewDir = normalize(u_camera_pos - v_world_pos);
    vec3 cDiffuse = vec3(0.0);
    vec3 cSpecular = vec3(0.0);
    for (int li = 0; li < 3; ++li) {
        if (li >= u_light_count) break;
        vec3 lp = u_obj_light_pos[li].xyz;
        vec3 toLight = lp - v_world_pos;
        float dist = length(toLight);
        vec3 L = dist > 1e-5 ? toLight / dist : vec3(0.0, 1.0, 0.0);
        // SiObjAmbAttenuation: cone smoothstep * angular dropoff, no distance falloff.
        float spot = 1.0;
        if (u_obj_light_params[li].x > 0.0) {
            float cosAngle = max(0.0, dot(-L, normalize(u_obj_light_dir[li].xyz)));
            spot = u_obj_light_params[li].w > u_obj_light_params[li].z
                 ? smoothstep(u_obj_light_params[li].z, u_obj_light_params[li].w, cosAngle)
                 : (cosAngle >= u_obj_light_params[li].z ? 1.0 : 0.0);
            spot *= pow(max(cosAngle, 0.0), u_obj_light_dir[li].w);
        }
        cDiffuse += u_obj_light_diffuse[li] * 2.0 * max(dot(n, L), 0.0) * spot * u_obj_light_components[li].x;
        vec3 h = normalize(L + viewDir);
        float spec = pow(max(dot(n, h), 0.0), max(u_shininess, 1.0));
        cSpecular += u_obj_light_specular[li] * 2.0 * spec * spot * u_obj_light_components[li].y;
    }

    vec3 cOut = (cBase * (cDiffuse + cLightMap * n.z)) + cSpecular;
    if (u_cube_set == 1) {
        // Cube variants of the family add the environment reflection term.
        cOut += textureCube(u_cube, reflect(-viewDir, n)).rgb * u_specular_color;
    }
    vec4 cFinal = tsComputeFoggedColor(cOut, u_opacity, tsComputeFogFactor(v_world_pos));
    return vec4(tsToneMapHDRColor(cFinal.rgb), cFinal.a);
}
)GLSL";
}

}  // namespace sushi::shaders::toyshop
