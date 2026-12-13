#include "fog.h"

/* iFog.shl with the values from Scripts/FogInclude.sds:
 *   vFogColor  = (0.1849, 0.1768, 0.1508)
 *   vFogParams = (near 0.0, far 26407.0332, max 19851.4063, glow 0.1537)
 * The near plane is zero in the shipped script. */
const char* sushi_toyshop_fog_snippet(void) {
    return
        "float tsComputeFogFactor(vec3 worldPos) {\n"
        "    // View-space depth; the original projects with mViewFog.\n"
        "    float depth = length(worldPos - u_camera_pos);\n"
        "    float fog = (depth - 0.0) / (26407.0332 - 0.0);\n"
        "    return clamp(fog, 0.0, 1.0);\n"
        "}\n"
        "vec4 tsComputeFoggedColor(vec3 cFinalColor, float glow, float fFog) {\n"
        "    float fogFactor = fFog * (1.0 - (dot(cFinalColor, vec3(0.3, 0.59, 0.11)) / 10.0));\n"
        "    fogFactor = min(fogFactor, 19851.4063);\n"
        "    vec3 cFogColor = vec3(0.1849, 0.1768, 0.1508);\n"
        "    vec4 cOut;\n"
        "    cOut.rgb = mix(cFinalColor, cFogColor, fogFactor);\n"
        "    cOut.a = mix(glow, fogFactor * 0.1537 + glow, fogFactor);\n"
        "    return cOut;\n"
        "}\n";
}
