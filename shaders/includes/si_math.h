#ifndef SUSHI_SHADERS_INCLUDES_SI_MATH_H
#define SUSHI_SHADERS_INCLUDES_SI_MATH_H

#ifdef __cplusplus
extern "C" {
#endif

/* Shared GLSL 1.20 math helpers used by the scene fragment shader:
 * sushiUv (D3D top-left -> OpenGL bottom-left) and shadowFactor. */
const char* sushi_si_math_snippet(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_INCLUDES_SI_MATH_H */
