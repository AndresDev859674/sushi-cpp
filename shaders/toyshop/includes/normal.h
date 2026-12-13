#ifndef SUSHI_SHADERS_TOYSHOP_INCLUDES_NORMAL_H
#define SUSHI_SHADERS_TOYSHOP_INCLUDES_NORMAL_H

#ifdef __cplusplus
extern "C" {
#endif

/* GLSL 1.20 tangent-space normal reconstruction shared by the Toy Shop
 * base/lightmap shaders (SiComputeNormalATI2Nxy style). */
const char* sushi_toyshop_normal_snippet(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_TOYSHOP_INCLUDES_NORMAL_H */
