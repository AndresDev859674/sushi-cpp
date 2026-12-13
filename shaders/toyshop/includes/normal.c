#include "normal.h"

const char* sushi_toyshop_normal_snippet(void) {
    return
        "vec3 tsComputeBumpNormal(vec2 uv) {\n"
        "    vec3 n = normalize(v_normal);\n"
        "    if (u_bump_set == 1) {\n"
        "        // SiComputeNormalATI2Nxy: v=2v-1; z=sqrt(1-dot(v.xy,v.xy));\n"
        "        // v.xy*=xyscale; normalize.\n"
        "        vec2 bxy = texture2D(u_bump, uv).xy * 2.0 - 1.0;\n"
        "        float bz = sqrt(max(0.0, 1.0 - dot(bxy, bxy)));\n"
        "        vec3 tn = normalize(vec3(bxy * u_bump_scale, bz));\n"
        "        vec3 T = length(v_tangent) > 0.0001 ? normalize(v_tangent) : vec3(1.0, 0.0, 0.0);\n"
        "        vec3 B = length(v_binormal) > 0.0001 ? normalize(v_binormal) : vec3(0.0, 1.0, 0.0);\n"
        "        n = normalize(T * tn.x + B * tn.y + n * tn.z);\n"
        "    }\n"
        "    return n;\n"
        "}\n";
}
