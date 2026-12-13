#include "si_math.h"

const char* sushi_si_math_snippet(void) {
    return
        "float shadowFactor(vec4 sc) {\n"
        "    if (u_shadow_enabled == 0) return 1.0;\n"
        "    if (sc.w == 0.0) return 1.0;\n"
        "    vec3 p = sc.xyz / sc.w;\n"
        "    vec2 uv = p.xy * 0.5 + 0.5;\n"
        "    float depth = p.z * 0.5 + 0.5;\n"
        "    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) return 1.0;\n"
        "    if (depth > 1.0 || depth < 0.0) return 1.0;\n"
        "    float stored = texture2D(u_shadow, uv).r;\n"
        "    float bias = 0.0015;\n"
        "    if (stored + bias < depth) return 0.35;   // shadowed (not full black; readable)\n"
        "    return 1.0;\n"
        "}\n"
        "vec2 sushiUv() {\n"
        "    // Sushi/D3D textures start at top-left; OpenGL samples from bottom-left.\n"
        "    return vec2(v_texcoord.x, 1.0 - v_texcoord.y);\n"
        "}\n";
}
