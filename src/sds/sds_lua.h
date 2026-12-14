#ifndef SUSHI_SDS_LUA_H
#define SUSHI_SDS_LUA_H

#include <stddef.h>

#include <lua.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Owned Lua 5.1 state configured for Sushi `.sds` scripts. */
typedef struct SdsLua SdsLua;

SdsLua* sds_lua_open(void);
void sds_lua_close(SdsLua* l);
lua_State* sds_lua_state(const SdsLua* l);

/* Load a preprocessed chunk. Returns 0 on success. */
int sds_lua_load(SdsLua* l, const char* chunkName, const char* text, size_t len);
/* Call a loaded chunk/function. Returns 0 on success. */
int sds_lua_pcall(SdsLua* l, int nargs, int nresults);
const char* sds_lua_last_error(const SdsLua* l);

#ifdef __cplusplus
}
#endif

#endif /* SUSHI_SDS_LUA_H */
