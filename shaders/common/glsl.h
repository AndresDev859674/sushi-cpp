#ifndef SUSHI_SHADERS_COMMON_GLSL_H
#define SUSHI_SHADERS_COMMON_GLSL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Every generated shader targets OpenGL 2.1 / GLSL 1.20. */
#define SUSHI_GLSL_VERSION_120 "#version 120\n"

/* Append `text` at `offset`, NUL-terminating when capacity allows.
 * Returns the total length that would result, excluding the terminating NUL,
 * so callers can size a buffer with out == NULL, cap == 0 first. */
size_t sushi_glsl_append(char* out, size_t cap, size_t offset, const char* text);

/* Append `#define MAX_BONES <n>` (no trailing newline). */
size_t sushi_glsl_append_max_bones(char* out, size_t cap, size_t offset, int max_bones);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SHADERS_COMMON_GLSL_H */
