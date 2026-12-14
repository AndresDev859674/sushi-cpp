#include "hdr_lightmap.h"

/* iHDR.shl Decode1010102HDR and ToneMapHDRColor. The curve constants are
 * uploaded from `shaderParam.LightMapToneMap*` (Scripts/ShaderParams.sds) and
 * default to the shipped values when no script ran. */
const char* sushi_toyshop_hdr_lightmap_snippet(void) {
    return
        "vec3 tsDecode1010102HDR(vec4 hdrSample) {\n"
        "    // Rescale the 1010102 sample (rgb * 4, alpha adds 0..3x).\n"
        "    vec3 result = hdrSample.rgb * 4.0 * (hdrSample.a * 3.0 + 1.0);\n"
        "    vec3 outLight;\n"
        "    outLight  = u_lightmap_tone_output_diff.x * clamp(u_lightmap_tone_helper_a.x * result, 0.0, 1.0);\n"
        "    outLight += u_lightmap_tone_output_diff.y * clamp(u_lightmap_tone_helper_a.z * result - u_lightmap_tone_helper_a.w, 0.0, 1.0);\n"
        "    outLight += u_lightmap_tone_output_diff.z * clamp(u_lightmap_tone_helper_b.x * result - u_lightmap_tone_helper_b.y, 0.0, 1.0);\n"
        "    outLight += u_lightmap_tone_output_diff.w * clamp(u_lightmap_tone_helper_b.z * result - u_lightmap_tone_helper_b.w, 0.0, 1.0);\n"
        "    return outLight;\n"
        "}\n"
        "vec3 tsToneMapHDRColor(vec3 cIn) {\n"
        "    // iHDR.shl ToneMapHDRColor: the shipped build uses the simple\n"
        "    // saturated divide by four.\n"
        "    return cIn * 0.25;\n"
        "}\n";
}
