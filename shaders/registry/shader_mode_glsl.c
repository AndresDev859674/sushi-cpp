#include "shader_mode_glsl.h"

const char* sushi_shader_mode_defines(void) {
    return
        "// Keep in sync with sushi::shaders::ShaderMode (static_assert in shader_mode.cpp).\n"
        "#define SUSHI_SHADER_GENERIC 0\n"
        "#define SUSHI_SHADER_SOLID_COLOR 1\n"
        "#define SUSHI_SHADER_FULL_BRIGHT 2\n"
        "#define SUSHI_SHADER_GAS_SIGN_FULL_BRIGHT 3\n"
        "#define SUSHI_SHADER_UNLIT_TEXTURE 4\n"
        "#define SUSHI_SHADER_LIGHTMAP_ONLY 5\n"
        "#define SUSHI_SHADER_UNLIT_ADD 6\n"
        "#define SUSHI_SHADER_LIGHTMAP_BASE 7\n"
        "#define SUSHI_SHADER_LIGHTMAP_ILLUMINATE 8\n"
        "#define SUSHI_SHADER_LIGHTMAP_ENV 9\n"
        "#define SUSHI_SHADER_ENV_GLASS 10\n"
        "#define SUSHI_SHADER_COLOR_VERTEX 11\n"
        "#define SUSHI_SHADER_FLOOR_REFLECTION 12\n"
        "#define SUSHI_SHADER_TABLE_REFLECTION 13\n"
        "#define SUSHI_SHADER_LAMP_FLARE 14\n"
        "#define SUSHI_SHADER_LAMP_FLARE_STREET 15\n"
        "#define SUSHI_SHADER_LAMP_BULB 16\n"
        "#define SUSHI_SHADER_LIGHT_CONE 17\n"
        "#define SUSHI_SHADER_LIGHT_CONE_ANGLED 18\n"
        "#define SUSHI_SHADER_WIRE_FRAME 19\n"
        "#define SUSHI_SHADER_TOYSHOP_BASE 20\n"
        "#define SUSHI_SHADER_TOYSHOP_PUDDLES 21\n"
        "#define SUSHI_SHADER_TOYSHOP_SIDEWALK 22\n";
}
