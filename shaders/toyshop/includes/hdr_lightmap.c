#include "hdr_lightmap.h"

/* iHDR.shl Decode1010102HDR. The source curve points are:
 *   input  (0.25, 1.0, 7.0, 16.0)
 *   output (0.3,  1.0, 2.0, 16.0)
 * ShaderParams.sds precomputes the lerp-step helpers; the values below are
 * those precomputed constants, not new tuning. */
const char* sushi_toyshop_hdr_lightmap_snippet(void) {
    return
        "vec3 tsDecode1010102HDR(vec4 hdrSample) {\n"
        "    // Rescale the 1010102 sample (rgb * 4, alpha adds 0..3x).\n"
        "    vec3 result = hdrSample.rgb * 4.0 * (hdrSample.a * 3.0 + 1.0);\n"
        "    vec3 outLight;\n"
        "    outLight  = 0.3  * clamp(4.0         * result, 0.0, 1.0);\n"
        "    outLight += 0.7  * clamp(1.3333333   * result - 0.3333333, 0.0, 1.0);\n"
        "    outLight += 1.0  * clamp(0.1666667   * result - 0.1666667, 0.0, 1.0);\n"
        "    outLight += 14.0 * clamp(0.1111111   * result - 0.7777778, 0.0, 1.0);\n"
        "    return outLight;\n"
        "}\n"
        "vec3 tsToneMapHDRColor(vec3 cIn) {\n"
        "    // iHDR.shl ToneMapHDRColor: the shipped build uses the simple\n"
        "    // saturated divide by four.\n"
        "    return cIn * 0.25;\n"
        "}\n";
}
