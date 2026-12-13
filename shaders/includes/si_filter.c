#include "si_filter.h"

/* Separable 9-tap Gaussian used by the bloom blur pass. The weights match the
 * existing renderer output exactly; keeping the filter here makes the pass
 * reusable by other fullscreen effects. */
const char* sushi_si_filter_snippet(void) {
    return
        "vec3 siFilterGaussian9(sampler2D image, vec2 uv, vec2 texel) {\n"
        "    vec3 c = texture2D(image, uv).rgb * 0.227027;\n"
        "    c += (texture2D(image, uv + texel).rgb + texture2D(image, uv - texel).rgb) * 0.1945946;\n"
        "    c += (texture2D(image, uv + texel * 2.0).rgb + texture2D(image, uv - texel * 2.0).rgb) * 0.1216216;\n"
        "    c += (texture2D(image, uv + texel * 3.0).rgb + texture2D(image, uv - texel * 3.0).rgb) * 0.054054;\n"
        "    c += (texture2D(image, uv + texel * 4.0).rgb + texture2D(image, uv - texel * 4.0).rgb) * 0.016216;\n"
        "    return c;\n"
        "}\n";
}
