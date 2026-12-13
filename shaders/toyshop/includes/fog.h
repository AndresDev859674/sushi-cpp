#ifndef SUSHI_SHADERS_TOYSHOP_INCLUDES_FOG_H
#define SUSHI_SHADERS_TOYSHOP_INCLUDES_FOG_H

#ifdef __cplusplus
extern "C" {
#endif

/* GLSL 1.20 port of iFog.shl (SiComputeFogFactor / SiComputeFoggedColor).
 * The including shader supplies u_camera_pos. */
const char* sushi_toyshop_fog_snippet(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_TOYSHOP_INCLUDES_FOG_H */
