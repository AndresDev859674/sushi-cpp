#include "reflection.h"

/* Projective reflection lookup, matching the iReflection.shl idea of sampling
 * cReflection with screen-projected coordinates. When the script-driven
 * reflection target is absent, the environment cube map supplies the color. */
const char* sushi_toyshop_reflection_snippet(void) {
    return
        "vec3 tsSampleReflection(vec2 uv, vec3 n, float strength) {\n"
        "    vec3 result = vec3(0.0);\n"
        "    if (u_reflection_set == 1) {\n"
        "        vec2 proj = gl_FragCoord.xy / max(u_resolution, vec2(1.0));\n"
        "        proj.y = 1.0 - proj.y;\n"
        "        result += texture2D(u_reflection, clamp(proj + n.xy * 0.1, 0.0, 1.0)).rgb;\n"
        "    }\n"
        "    if (u_cube_set == 1) {\n"
        "        vec3 viewDir = normalize(u_camera_pos - v_world_pos);\n"
        "        result += textureCube(u_cube, reflect(-viewDir, n)).rgb;\n"
        "    }\n"
        "    return result * strength;\n"
        "}\n";
}
