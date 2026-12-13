#include "glsl.h"

#include <stdio.h>
#include <string.h>

size_t sushi_glsl_append(char* out, size_t cap, size_t offset, const char* text) {
    if (!text) return offset;
    size_t len = strlen(text);
    if (out && cap > 0 && offset < cap) {
        size_t room = cap - offset - 1;
        size_t copy = len < room ? len : room;
        if (copy > 0) memcpy(out + offset, text, copy);
        out[offset + copy] = '\0';
    }
    return offset + len;
}

size_t sushi_glsl_append_max_bones(char* out, size_t cap, size_t offset, int max_bones) {
    char line[48];
    snprintf(line, sizeof line, "#define MAX_BONES %d", max_bones);
    return sushi_glsl_append(out, cap, offset, line);
}
