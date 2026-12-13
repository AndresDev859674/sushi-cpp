#ifndef SUSHI_SHADERS_INCLUDES_SI_SKINNING_H
#define SUSHI_SHADERS_INCLUDES_SI_SKINNING_H

#ifdef __cplusplus
extern "C" {
#endif

/* GLSL 1.20 port of the skinning helpers from SiSkinning.shl.
 * The including shader must declare `uniform mat4 u_bones[MAX_BONES];`. */
const char* sushi_si_skinning_snippet(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_INCLUDES_SI_SKINNING_H */
