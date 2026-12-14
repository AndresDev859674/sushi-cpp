#ifndef SUSHI_SDS_PREPROCESS_H
#define SUSHI_SDS_PREPROCESS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Resolve one `#include "name"` directive. On success the callback sets
 * *text (malloc'd, freed by the preprocessor) and *len and returns 0.
 * On failure it returns -1. */
typedef int (*SdsIncludeFn)(const char* name, char** text, size_t* len, void* user);

/* Strip `//` comments outside strings and expand `#include "..."` lines.
 * Returns 0 on success and stores a malloc'd buffer in *out (free with free()).
 * On error writes to err and returns -1. */
int sds_preprocess(const char* source, size_t len, SdsIncludeFn include, void* user,
                   char** out, size_t* outLen, char* err, size_t errCap);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SDS_PREPROCESS_H */
