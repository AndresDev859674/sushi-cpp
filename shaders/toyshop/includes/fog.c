#include "fog.h"

/* iFog.shl driven by `shaderParam.vFogColor` / `vFogParams`
 * (Scripts/FogInclude.sds). Defaults are the shipped Toy Shop values. */
const char* sushi_toyshop_fog_snippet(void) {
    return
        "float tsComputeFogFactor(vec3 worldPos) {\n"
        "    // View-space depth; the original projects with mViewFog.\n"
        "    float depth = length(worldPos - u_camera_pos);\n"
        "    float fog = (depth - u_fog_params.x) / max(u_fog_params.y - u_fog_params.x, 1e-4);\n"
        "    return clamp(fog, 0.0, 1.0);\n"
        "}\n"
        "vec4 tsComputeFoggedColor(vec3 cFinalColor, float glow, float fFog) {\n"
        "    float fogFactor = fFog * (1.0 - (dot(cFinalColor, vec3(0.3, 0.59, 0.11)) / 10.0));\n"
        "    fogFactor = min(fogFactor, u_fog_params.z);\n"
        "    vec4 cOut;\n"
        "    cOut.rgb = mix(cFinalColor, u_fog_color, fogFactor);\n"
        "    cOut.a = mix(glow, fogFactor * u_fog_params.w + glow, fogFactor);\n"
        "    return cOut;\n"
        "}\n";
}
