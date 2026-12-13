#include "si_depth_of_field.h"

const char* sushi_si_depth_of_field_snippet(void) {
    return
        "float siDepthOfFieldCoc(float depth, float focusDepth, float focusRange) {\n"
        "    float d = abs(depth - focusDepth);\n"
        "    return clamp(d / max(focusRange, 1e-4), 0.0, 1.0);\n"
        "}\n";
}
