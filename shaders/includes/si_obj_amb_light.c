#include "si_obj_amb_light.h"

const char* sushi_si_obj_amb_light_snippet(void) {
    return
        "vec3 siObjAmbLight(vec3 worldPos, vec3 viewWS) {\n"
        "    vec3 lightVecWS[3];\n"
        "    for (int i = 0; i < 3; ++i) {\n"
        "        vec3 L = u_amb_pos[i].xyz - worldPos;\n"
        "        float dist = length(L);\n"
        "        lightVecWS[i] = dist > 1e-6 ? L / dist : vec3(0.0, 1.0, 0.0);\n"
        "    }\n"
        "    vec3 spec = vec3(0.0);\n"
        "    for (int i = 0; i < 3; ++i) {\n"
        "        if (i >= u_amb_count) break;\n"
        "        float cosAngle = max(0.0, -dot(lightVecWS[i], normalize(u_amb_dir[i].xyz)));\n"
        "        float spot = smoothstep(u_amb_cone[i].x, u_amb_cone[i].y, cosAngle);\n"
        "        float atten = spot * pow(max(cosAngle, 1e-4), u_amb_cone[i].z);\n"
        "        spec += u_amb_color[i].rgb * atten * pow(max(dot(-viewWS, lightVecWS[i]), 0.0), u_back_exp);\n"
        "    }\n"
        "    return u_ambient_light + u_back_strength * spec;\n"
        "}\n";
}
