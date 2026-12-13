#ifndef SUSHI_SHADERS_TOYSHOP_INCLUDES_REFLECTION_H
#define SUSHI_SHADERS_TOYSHOP_INCLUDES_REFLECTION_H

#ifdef __cplusplus
extern "C" {
#endif

/* GLSL 1.20 reflection helper for the Toy Shop street/sidewalk shaders.
 * Uses the planar reflection target when available and falls back to the
 * environment cube map. */
const char* sushi_toyshop_reflection_snippet(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_TOYSHOP_INCLUDES_REFLECTION_H */
