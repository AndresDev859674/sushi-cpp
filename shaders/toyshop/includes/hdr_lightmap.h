#ifndef SUSHI_SHADERS_TOYSHOP_INCLUDES_HDR_LIGHTMAP_H
#define SUSHI_SHADERS_TOYSHOP_INCLUDES_HDR_LIGHTMAP_H

#ifdef __cplusplus
extern "C" {
#endif

/* GLSL 1.20 port of iHDR.shl:
 *   Decode1010102HDR  - A2r10g10b10 lightmap decode + tone curve
 *   ToneMapHDRColor   - final back-buffer compression
 * Curve constants come from Scripts/ShaderParams.sds. */
const char* sushi_toyshop_hdr_lightmap_snippet(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_TOYSHOP_INCLUDES_HDR_LIGHTMAP_H */
