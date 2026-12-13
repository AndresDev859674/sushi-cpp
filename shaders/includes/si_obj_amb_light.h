#ifndef SUSHI_SHADERS_INCLUDES_SI_OBJ_AMB_LIGHT_H
#define SUSHI_SHADERS_INCLUDES_SI_OBJ_AMB_LIGHT_H

#ifdef __cplusplus
extern "C" {
#endif

/* GLSL 1.20 port of the per-object ambient light loop from SiObjAmbLight.shl.
 * The including shader supplies u_ambient_light, u_back_strength, u_back_exp,
 * u_amb_count, u_amb_pos[3], u_amb_color[3], u_amb_dir[3] and u_amb_cone[3]. */
const char* sushi_si_obj_amb_light_snippet(void);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_INCLUDES_SI_OBJ_AMB_LIGHT_H */
