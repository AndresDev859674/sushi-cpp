#include "si_skinning.h"

/* Mirrors the original SiSkinning helper:
 *   result = v + sum(w * (M * v - v));  equivalent to sum(w * M * v) when
 *   the weights sum to one. */
const char* sushi_si_skinning_snippet(void) {
    return
        "vec4 skinPoint(vec4 p, float w, int idx) {\n"
        "    if (w == 0.0) return vec4(0.0);\n"
        "    return w * (u_bones[idx] * p - p);\n"
        "}\n"
        "vec3 skinNormal(vec3 n, float w, int idx) {\n"
        "    if (w == 0.0) return vec3(0.0);\n"
        "    return w * (mat3(u_bones[idx][0].xyz, u_bones[idx][1].xyz, u_bones[idx][2].xyz) * n);\n"
        "}\n";
}
