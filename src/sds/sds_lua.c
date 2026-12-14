#include "sds_lua.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <lauxlib.h>
#include <lualib.h>

struct SdsLua {
    lua_State* L;
    char error[1024];
};

static int l_math_mod(lua_State* L) {
    lua_Number a = luaL_checknumber(L, 1);
    lua_Number b = luaL_checknumber(L, 2);
    if (b == 0.0) { lua_pushnumber(L, 0.0); return 1; }
    lua_pushnumber(L, fmod(a, b));
    return 1;
}

static int l_table_getn(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_pushnumber(L, (lua_Number)lua_objlen(L, 1));
    return 1;
}

static int l_table_foreach(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    lua_pushnil(L);
    while (lua_next(L, 1) != 0) {
        lua_pushvalue(L, 2);
        lua_pushvalue(L, -3);
        lua_pushvalue(L, -3);
        if (lua_pcall(L, 2, 1, 0) != 0) return lua_error(L);
        if (!lua_isnil(L, -1)) return 1;
        lua_pop(L, 2);
    }
    lua_pushnil(L);
    return 1;
}

static int l_table_foreachi(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    int n = (int)lua_objlen(L, 1);
    for (int i = 1; i <= n; ++i) {
        lua_pushvalue(L, 2);
        lua_pushnumber(L, (lua_Number)i);
        lua_rawgeti(L, 1, i);
        if (lua_pcall(L, 2, 1, 0) != 0) return lua_error(L);
        if (!lua_isnil(L, -1)) return 1;
        lua_pop(L, 1);
    }
    lua_pushnil(L);
    return 1;
}

/* Lua 5.0 names kept by the Sushi scripts but removed from 5.1. */
static void install_compat(lua_State* L) {
    lua_getglobal(L, "math");
    lua_pushcfunction(L, l_math_mod);
    lua_setfield(L, -2, "mod");
    lua_pop(L, 1);

    lua_getglobal(L, "table");
    lua_getfield(L, -1, "getn");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushcfunction(L, l_table_getn); lua_setfield(L, -2, "getn"); }
    else lua_pop(L, 1);
    lua_getfield(L, -1, "foreach");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushcfunction(L, l_table_foreach); lua_setfield(L, -2, "foreach"); }
    else lua_pop(L, 1);
    lua_getfield(L, -1, "foreachi");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushcfunction(L, l_table_foreachi); lua_setfield(L, -2, "foreachi"); }
    else lua_pop(L, 1);
    lua_pop(L, 1);

    lua_getglobal(L, "string");
    lua_getfield(L, -1, "gfind");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_getfield(L, -1, "gmatch");
        lua_setfield(L, -2, "gfind");
    } else lua_pop(L, 1);
    lua_pop(L, 1);
}

SdsLua* sds_lua_open(void) {
    SdsLua* l = (SdsLua*)calloc(1, sizeof(SdsLua));
    if (!l) return NULL;
    l->L = luaL_newstate();
    if (!l->L) { free(l); return NULL; }
    lua_pushcfunction(l->L, luaopen_base); lua_call(l->L, 0, 0);
    lua_pushcfunction(l->L, luaopen_table); lua_call(l->L, 0, 0);
    lua_pushcfunction(l->L, luaopen_string); lua_call(l->L, 0, 0);
    lua_pushcfunction(l->L, luaopen_math); lua_call(l->L, 0, 0);
    install_compat(l->L);
    return l;
}

void sds_lua_close(SdsLua* l) {
    if (!l) return;
    if (l->L) lua_close(l->L);
    free(l);
}

lua_State* sds_lua_state(const SdsLua* l) { return l ? l->L : NULL; }

int sds_lua_load(SdsLua* l, const char* chunkName, const char* text, size_t len) {
    int rc = luaL_loadbuffer(l->L, text, len, chunkName);
    if (rc != 0) {
        const char* msg = lua_tostring(l->L, -1);
        snprintf(l->error, sizeof l->error, "%s", msg ? msg : "lua load failed");
        lua_pop(l->L, 1);
        return -1;
    }
    return 0;
}

int sds_lua_pcall(SdsLua* l, int nargs, int nresults) {
    int rc = lua_pcall(l->L, nargs, nresults, 0);
    if (rc != 0) {
        const char* msg = lua_tostring(l->L, -1);
        snprintf(l->error, sizeof l->error, "%s", msg ? msg : "lua call failed");
        lua_pop(l->L, 1);
        return -1;
    }
    return 0;
}

const char* sds_lua_last_error(const SdsLua* l) { return l ? l->error : "no lua state"; }
