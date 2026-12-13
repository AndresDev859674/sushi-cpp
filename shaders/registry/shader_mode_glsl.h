#ifndef SUSHI_SHADERS_REGISTRY_SHADER_MODE_GLSL_H
#define SUSHI_SHADERS_REGISTRY_SHADER_MODE_GLSL_H

#ifdef __cplusplus
extern "C" {
#endif

/* Numeric selectors shared by C++ (ShaderMode) and GLSL (u_shader_mode).
 * shader_mode.cpp static_asserts that these match the C++ enum. */
#define SUSHI_SHADER_GENERIC 0
#define SUSHI_SHADER_SOLID_COLOR 1
#define SUSHI_SHADER_FULL_BRIGHT 2
#define SUSHI_SHADER_GAS_SIGN_FULL_BRIGHT 3
#define SUSHI_SHADER_UNLIT_TEXTURE 4
#define SUSHI_SHADER_LIGHTMAP_ONLY 5
#define SUSHI_SHADER_UNLIT_ADD 6
#define SUSHI_SHADER_LIGHTMAP_BASE 7
#define SUSHI_SHADER_LIGHTMAP_ILLUMINATE 8
#define SUSHI_SHADER_LIGHTMAP_ENV 9
#define SUSHI_SHADER_ENV_GLASS 10
#define SUSHI_SHADER_COLOR_VERTEX 11
#define SUSHI_SHADER_FLOOR_REFLECTION 12
#define SUSHI_SHADER_TABLE_REFLECTION 13
#define SUSHI_SHADER_LAMP_FLARE 14
#define SUSHI_SHADER_LAMP_FLARE_STREET 15
#define SUSHI_SHADER_LAMP_BULB 16
#define SUSHI_SHADER_LIGHT_CONE 17
#define SUSHI_SHADER_LIGHT_CONE_ANGLED 18

/* GLSL `#define` block injected into the scene fragment shader. */
const char* sushi_shader_mode_defines(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_REGISTRY_SHADER_MODE_GLSL_H */
