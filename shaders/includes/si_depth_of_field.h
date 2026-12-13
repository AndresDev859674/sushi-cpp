#ifndef SUSHI_SHADERS_INCLUDES_SI_DEPTH_OF_FIELD_H
#define SUSHI_SHADERS_INCLUDES_SI_DEPTH_OF_FIELD_H

#ifdef __cplusplus
extern "C" {
#endif

/* GLSL 1.20 depth-of-field helper from SiDepthOfField.shl.
 * The original multi-pass DOF render targets are not wired into this renderer
 * yet; this is the reusable circle-of-confusion calculation only. */
const char* sushi_si_depth_of_field_snippet(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_INCLUDES_SI_DEPTH_OF_FIELD_H */
