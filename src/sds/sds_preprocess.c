#include "sds_preprocess.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char* data;
    size_t len;
    size_t cap;
    int failed;
} Buffer;

static int buffer_reserve(Buffer* b, size_t extra) {
    if (b->failed) return -1;
    size_t need = b->len + extra + 1;
    if (need <= b->cap) return 0;
    size_t cap = b->cap ? b->cap : 256;
    while (cap < need) cap *= 2;
    char* p = (char*)realloc(b->data, cap);
    if (!p) { b->failed = 1; return -1; }
    b->data = p;
    b->cap = cap;
    return 0;
}

static int buffer_put(Buffer* b, const char* text, size_t n) {
    if (buffer_reserve(b, n) != 0) return -1;
    memcpy(b->data + b->len, text, n);
    b->len += n;
    b->data[b->len] = '\0';
    return 0;
}

static int buffer_putc(Buffer* b, char c) { return buffer_put(b, &c, 1); }

static int preprocess_into(const char* source, size_t len, SdsIncludeFn include, void* user,
                           Buffer* out, int depth, char* err, size_t errCap);

static int handle_include(const char* source, size_t len, size_t* pos, SdsIncludeFn include, void* user,
                          Buffer* out, int depth, char* err, size_t errCap) {
    /* *pos points at '#'. Parse `#include "name"` up to the end of the line. */
    size_t i = *pos + 1;
    while (i < len && (source[i] == ' ' || source[i] == '\t')) ++i;
    const char kw[] = "include";
    size_t k = 0;
    while (i < len && k < sizeof(kw) - 1 && source[i] == kw[k]) { ++i; ++k; }
    if (k != sizeof(kw) - 1) return 0;   /* not an include: leave it alone */
    while (i < len && (source[i] == ' ' || source[i] == '\t')) ++i;
    if (i >= len || source[i] != '"') return 0;
    ++i;
    size_t start = i;
    while (i < len && source[i] != '"' && source[i] != '\n') ++i;
    if (i >= len || source[i] != '"') {
        snprintf(err, errCap, "unterminated #include");
        return -1;
    }
    char name[512];
    size_t n = i - start;
    if (n >= sizeof name) n = sizeof name - 1;
    memcpy(name, source + start, n);
    name[n] = '\0';
    /* Skip to the end of the line. */
    while (i < len && source[i] != '\n') ++i;
    if (i < len) ++i;
    *pos = i;

    char* inc = NULL;
    size_t incLen = 0;
    if (!include || include(name, &inc, &incLen, user) != 0) {
        snprintf(err, errCap, "cannot resolve #include \"%s\"", name);
        return -1;
    }
    int rc = preprocess_into(inc, incLen, include, user, out, depth + 1, err, errCap);
    free(inc);
    return rc;
}

static int preprocess_into(const char* source, size_t len, SdsIncludeFn include, void* user,
                           Buffer* out, int depth, char* err, size_t errCap) {
    if (depth > 16) { snprintf(err, errCap, "#include nesting too deep"); return -1; }
    char quote = 0;
    int escape = 0;
    int lineStart = 1;
    size_t i = 0;
    while (i < len) {
        char c = source[i];
        if (quote) {
            if (buffer_putc(out, c) != 0) return -1;
            if (escape) escape = 0;
            else if (c == '\\') escape = 1;
            else if (c == quote) quote = 0;
            if (c == '\n') quote = 0;   /* unterminated string: recover at newline */
            ++i;
            continue;
        }
        if (c == '"' || c == '\'') {
            quote = c;
            lineStart = 0;
            if (buffer_putc(out, c) != 0) return -1;
            ++i;
            continue;
        }
        if (c == '/' && i + 1 < len && source[i + 1] == '/') {
            while (i < len && source[i] != '\n') ++i;
            continue;
        }
        if (c == '/' && i + 1 < len && source[i + 1] == '*') {
            /* C-style block comment, used by the Sushi scripts. Keep newlines. */
            i += 2;
            while (i < len && !(source[i] == '*' && i + 1 < len && source[i + 1] == '/')) {
                if (source[i] == '\n' && buffer_putc(out, '\n') != 0) return -1;
                ++i;
            }
            if (i < len) i += 2;
            continue;
        }
        if (c == '#' && lineStart) {
            size_t before = i;
            if (handle_include(source, len, &i, include, user, out, depth, err, errCap) != 0) return -1;
            if (i != before) { lineStart = 1; continue; }
            /* Not an include: copy the '#' and continue normally. */
            i = before;
        }
        if (buffer_putc(out, c) != 0) return -1;
        if (c == '\n') lineStart = 1;
        else if (!isspace((unsigned char)c)) lineStart = 0;
        ++i;
    }
    return 0;
}

int sds_preprocess(const char* source, size_t len, SdsIncludeFn include, void* user,
                   char** out, size_t* outLen, char* err, size_t errCap) {
    Buffer b = {0};
    if (err && errCap) err[0] = '\0';
    if (preprocess_into(source, len, include, user, &b, 0, err, errCap) != 0 || b.failed) {
        free(b.data);
        return -1;
    }
    if (!b.data) {
        b.data = (char*)malloc(1);
        if (!b.data) return -1;
        b.data[0] = '\0';
    }
    *out = b.data;
    *outLen = b.len;
    return 0;
}
