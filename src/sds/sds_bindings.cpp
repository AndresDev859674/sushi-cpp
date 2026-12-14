#include "sds_bindings.hpp"

#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include <lauxlib.h>
#include <lualib.h>

namespace sushi::sds {

void ScriptContext::recordUnknown(const std::string& text) {
    // Keep the first occurrences; the full list stays inspectable by the host.
    if (unknownCalls.size() < 512) unknownCalls.push_back(text);
}

bool ScriptContext::recordUnknownUnique(const std::string& text) {
    for (const std::string& existing : unknownCalls) if (existing == text) return false;
    if (unknownCalls.size() >= 512) return false;
    unknownCalls.push_back(text);
    return true;
}

namespace {

ScriptContext* ctx_of(lua_State* L, int upvalue = 1) {
    return static_cast<ScriptContext*>(lua_touserdata(L, lua_upvalueindex(upvalue)));
}

std::string value_repr(lua_State* L, int idx) {
    switch (lua_type(L, idx)) {
        case LUA_TNIL: return "nil";
        case LUA_TBOOLEAN: return lua_toboolean(L, idx) ? "true" : "false";
        case LUA_TNUMBER: {
            char b[64];
            std::snprintf(b, sizeof b, "%.4g", lua_tonumber(L, idx));
            return b;
        }
        case LUA_TSTRING: return std::string("\"") + lua_tostring(L, idx) + "\"";
        case LUA_TTABLE: {
            lua_getfield(L, idx, "name");
            if (lua_isstring(L, -1)) {
                std::string n = lua_tostring(L, -1);
                lua_pop(L, 1);
                return "{" + n + "}";
            }
            lua_pop(L, 1);
            return "table";
        }
        default: return lua_typename(L, lua_type(L, idx));
    }
}

std::string args_repr(lua_State* L) {
    std::string out;
    int n = lua_gettop(L);
    for (int i = 1; i <= n; ++i) {
        if (i > 1) out += ", ";
        out += value_repr(L, i);
    }
    return out;
}

void reg(lua_State* L, ScriptContext* ctx, const char* name, lua_CFunction fn) {
    lua_pushlightuserdata(L, ctx);
    lua_pushcclosure(L, fn, 1);
    lua_setglobal(L, name);
}

std::string target_name(lua_State* L, int idx) {
    if (lua_istable(L, idx)) {
        lua_getfield(L, idx, "name");
        std::string n = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
        lua_pop(L, 1);
        return n;
    }
    if (lua_isstring(L, idx)) return lua_tostring(L, idx);
    return "";
}

void push_target(lua_State* L, const RenderTargetDesc& t) {
    lua_newtable(L);
    lua_pushstring(L, t.name.c_str()); lua_setfield(L, -2, "name");
    lua_pushinteger(L, t.width); lua_setfield(L, -2, "width");
    lua_pushinteger(L, t.height); lua_setfield(L, -2, "height");
    lua_pushinteger(L, lua_Integer(t.format)); lua_setfield(L, -2, "format");
    lua_pushboolean(L, t.kind == TargetKind::Depth); lua_setfield(L, -2, "depth");
}

/* ------------------------------ vectors ------------------------------ */

int vector_new(lua_State* L, int n) {
    static const char* fields[] = {"x", "y", "z", "w"};
    // `AtiVector4:new(...)` passes the class table as self; `.new(...)` does not.
    int first = lua_istable(L, 1) ? 2 : 1;
    // Read arguments before pushing the result table: positive stack indices
    // would otherwise point at the new table.
    float values[4] = {0, 0, 0, 0};
    for (int i = 0; i < n; ++i) values[i] = float(luaL_optnumber(L, first + i, 0.0));
    lua_newtable(L);
    for (int i = 0; i < n; ++i) {
        lua_pushnumber(L, values[i]);
        lua_setfield(L, -2, fields[i]);
    }
    return 1;
}

void push_vector(lua_State* L, const float* values, int n) {
    static const char* fields[] = {"x", "y", "z", "w"};
    lua_newtable(L);
    for (int i = 0; i < n; ++i) {
        lua_pushnumber(L, values[i]);
        lua_setfield(L, -2, fields[i]);
    }
}

int l_vector3_new(lua_State* L) { return vector_new(L, 3); }
int l_vector4_new(lua_State* L) { return vector_new(L, 4); }

int l_vector3_tostring(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "x"); lua_getfield(L, 1, "y"); lua_getfield(L, 1, "z");
    char b[128];
    std::snprintf(b, sizeof b, "%g %g %g", lua_tonumber(L, -3), lua_tonumber(L, -2), lua_tonumber(L, -1));
    lua_pushstring(L, b);
    return 1;
}

int l_vector4_tostring(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "x"); lua_getfield(L, 1, "y"); lua_getfield(L, 1, "z"); lua_getfield(L, 1, "w");
    char b[160];
    std::snprintf(b, sizeof b, "%g %g %g %g", lua_tonumber(L, -4), lua_tonumber(L, -3),
                  lua_tonumber(L, -2), lua_tonumber(L, -1));
    lua_pushstring(L, b);
    return 1;
}

/* ------------------------------ matrices ------------------------------ */

void matrix_from_table(lua_State* L, int idx, glm::mat4& out) {
    out = glm::mat4(0.0f);
    lua_getfield(L, idx, "m");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); out = glm::mat4(1.0f); return; }
    float v[16] = {0};
    for (int i = 0; i < 16; ++i) {
        lua_rawgeti(L, -1, i);
        v[i] = float(lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    // Scripts index `.m` with 0-based D3D row-major order.
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            out[c][r] = v[r * 4 + c];
}

void push_matrix(lua_State* L, const glm::mat4& m) {
    lua_newtable(L);
    lua_newtable(L);
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
            lua_pushnumber(L, m[c][r]);
            lua_rawseti(L, -2, r * 4 + c);
        }
    lua_setfield(L, -2, "m");
    luaL_getmetatable(L, "sds.matrix");
    lua_setmetatable(L, -2);
}

int l_matrix_inverse(lua_State* L) {
    glm::mat4 m;
    matrix_from_table(L, 1, m);
    push_matrix(L, glm::inverse(m));
    return 1;
}

int l_matrix_transpose(lua_State* L) {
    glm::mat4 m;
    matrix_from_table(L, 1, m);
    push_matrix(L, glm::transpose(m));
    return 1;
}

int l_matrix_index(lua_State* L) {
    const char* key = lua_tostring(L, 2);
    if (key && std::strcmp(key, "Inverse") == 0) { lua_pushcfunction(L, l_matrix_inverse); return 1; }
    if (key && std::strcmp(key, "Transpose") == 0) { lua_pushcfunction(L, l_matrix_transpose); return 1; }
    lua_rawget(L, 1);
    return 1;
}

int l_matrix_new(lua_State* L) {
    // `AtiMatrix:new(...)` passes the class table as self; `.new(...)` does not.
    int first = lua_istable(L, 1) ? 2 : 1;
    // Read arguments before pushing result tables (see vector_new).
    float values[16];
    for (int i = 0; i < 16; ++i)
        values[i] = float(luaL_optnumber(L, first + i, (i % 5 == 0) ? 1.0 : 0.0));
    lua_newtable(L);
    lua_newtable(L);
    for (int i = 0; i < 16; ++i) {
        lua_pushnumber(L, values[i]);
        lua_rawseti(L, -2, i);
    }
    lua_setfield(L, -2, "m");
    luaL_getmetatable(L, "sds.matrix");
    lua_setmetatable(L, -2);
    return 1;
}

/* ------------------------------ UI objects ------------------------------ */

int l_ui_noop(lua_State*) { return 0; }

int l_ui_get_value(lua_State* L) {
    lua_getfield(L, 1, "_value");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushnumber(L, 0.0); }
    return 1;
}
int l_ui_set_value(lua_State* L) {
    lua_settop(L, 2);
    lua_setfield(L, 1, "_value");
    return 0;
}
int l_ui_get_text(lua_State* L) {
    lua_getfield(L, 1, "_text");
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushstring(L, ""); }
    return 1;
}
int l_ui_set_text(lua_State* L) {
    lua_settop(L, 2);
    lua_setfield(L, 1, "_text");
    return 0;
}
int l_ui_zero(lua_State* L) { lua_pushnumber(L, 0.0); return 1; }

int l_ui_index(lua_State* L) {
    const char* key = lua_tostring(L, 2);
    if (key) {
        if (std::strcmp(key, "GetValue") == 0) { lua_pushcfunction(L, l_ui_get_value); return 1; }
        if (std::strcmp(key, "SetValue") == 0) { lua_pushcfunction(L, l_ui_set_value); return 1; }
        if (std::strcmp(key, "GetText") == 0) { lua_pushcfunction(L, l_ui_get_text); return 1; }
        if (std::strcmp(key, "SetText") == 0) { lua_pushcfunction(L, l_ui_set_text); return 1; }
        if (std::strcmp(key, "GetValueRed") == 0 || std::strcmp(key, "GetValueGreen") == 0 ||
            std::strcmp(key, "GetValueBlue") == 0 || std::strcmp(key, "GetTextSize") == 0 ||
            std::strcmp(key, "GetTextScreenLength") == 0 || std::strcmp(key, "GetWidth") == 0 ||
            std::strcmp(key, "GetHeight") == 0 || std::strcmp(key, "GetX") == 0 ||
            std::strcmp(key, "GetY") == 0) { lua_pushcfunction(L, l_ui_zero); return 1; }
    }
    lua_pushcfunction(L, l_ui_noop);
    return 1;
}

int l_ui_new(lua_State* L) {
    lua_newtable(L);
    luaL_getmetatable(L, "sds.ui");
    lua_setmetatable(L, -2);
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_setfield(L, -2, "_type");
    return 1;
}

int l_create_ui_label(lua_State* L) {
    lua_newtable(L);
    luaL_getmetatable(L, "sds.ui");
    lua_setmetatable(L, -2);
    lua_pushstring(L, "UILabel");
    lua_setfield(L, -2, "_type");
    return 1;
}

void register_ui(lua_State* L, const char* name) {
    lua_newtable(L);
    lua_pushstring(L, name);
    lua_pushcclosure(L, l_ui_new, 1);
    lua_setfield(L, -2, "new");
    lua_setglobal(L, name);
}

/* ------------------------------ engine API ------------------------------ */

int l_get_screen_width(lua_State* L) { lua_pushnumber(L, ctx_of(L)->screenWidth); return 1; }
int l_get_screen_height(lua_State* L) { lua_pushnumber(L, ctx_of(L)->screenHeight); return 1; }
int l_get_world_time(lua_State* L) { lua_pushnumber(L, ctx_of(L)->worldTime); return 1; }
int l_get_camera_index(lua_State* L) { lua_pushnumber(L, ctx_of(L)->cameraIndex); return 1; }
int l_is_manual_camera(lua_State* L) { lua_pushboolean(L, ctx_of(L)->manualCamera); return 1; }
int l_is_camera_on_fly_path(lua_State* L) { lua_pushboolean(L, ctx_of(L)->cameraOnFlyPath); return 1; }

int l_get_camera_position(lua_State* L) {
    const glm::vec3 p = ctx_of(L)->cameraPosition;
    const float v[3] = {p.x, p.y, p.z};
    push_vector(L, v, 3);
    return 1;
}

int l_get_matrix_view(lua_State* L) {
    push_matrix(L, ctx_of(L)->viewMatrix);
    return 1;
}

int l_create_color_buffer(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    const char* name = luaL_checkstring(L, 1);
    int w = int(luaL_optnumber(L, 2, c->screenWidth));
    int h = int(luaL_optnumber(L, 3, c->screenHeight));
    uint32_t format = uint32_t(luaL_optnumber(L, 4, 0));
    bool autoMip = lua_toboolean(L, 5) != 0;
    push_target(L, c->graph.createColorBuffer(name, w, h, format, autoMip));
    return 1;
}

int l_create_z_buffer(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    const char* name = luaL_checkstring(L, 1);
    int w = int(luaL_optnumber(L, 2, c->screenWidth));
    int h = int(luaL_optnumber(L, 3, c->screenHeight));
    int bits = int(luaL_optnumber(L, 4, 24));
    push_target(L, c->graph.createZBuffer(name, w, h, bits));
    return 1;
}

int l_set_render_target(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::SetRenderTarget;
    cmd.name = "SetRenderTarget";
    cmd.x = int(luaL_optnumber(L, 1, 0));
    cmd.target = target_name(L, 2);
    cmd.target2 = target_name(L, 3);
    c->graph.command(std::move(cmd));
    return 0;
}

int l_set_viewport(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::SetViewport;
    cmd.name = "SetViewport";
    cmd.x = int(luaL_optnumber(L, 1, 0)); cmd.y = int(luaL_optnumber(L, 2, 0));
    cmd.w = int(luaL_optnumber(L, 3, c->screenWidth)); cmd.h = int(luaL_optnumber(L, 4, c->screenHeight));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_set_viewport_absolute(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::SetViewportAbsolute;
    cmd.name = "SetViewportAbsolute";
    cmd.x = int(luaL_optnumber(L, 1, 0)); cmd.y = int(luaL_optnumber(L, 2, 0));
    cmd.w = int(luaL_optnumber(L, 3, c->screenWidth)); cmd.h = int(luaL_optnumber(L, 4, c->screenHeight));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_set_scissor(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::SetScissor;
    cmd.name = "SetScissor";
    cmd.x = int(luaL_optnumber(L, 1, 0)); cmd.y = int(luaL_optnumber(L, 2, 0));
    cmd.w = int(luaL_optnumber(L, 3, c->screenWidth)); cmd.h = int(luaL_optnumber(L, 4, c->screenHeight));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_set_clear_color(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::SetClearColor;
    cmd.name = "SetClearColor";
    for (int i = 1; i <= 4; ++i) cmd.args.push_back(value_repr(L, i));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_set_clear_z(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::SetClearZ;
    cmd.name = "SetClearZ";
    cmd.args.push_back(value_repr(L, 1));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_clear(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::Clear;
    cmd.name = "Clear";
    cmd.args.push_back(value_repr(L, 1));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_set_projection(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::SetProjectionBasedOnViewport;
    cmd.name = "SetProjectionBasedOnViewport";
    c->graph.command(std::move(cmd));
    return 0;
}

int make_draw_command(lua_State* L, PassCommandKind kind, const char* name, int shaderArg, int passArg) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = kind;
    cmd.name = name;
    if (shaderArg > 0 && shaderArg <= lua_gettop(L)) cmd.shader = lua_isstring(L, shaderArg) ? lua_tostring(L, shaderArg) : "";
    if (passArg > 0 && passArg <= lua_gettop(L)) cmd.pass = lua_isstring(L, passArg) ? lua_tostring(L, passArg) : "";
    for (int i = 1; i <= lua_gettop(L); ++i) cmd.args.push_back(value_repr(L, i));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_draw_scene(lua_State* L) { return make_draw_command(L, PassCommandKind::DrawScene, "DrawScene", 1, 0); }
int l_draw_objects(lua_State* L) { return make_draw_command(L, PassCommandKind::DrawObjects, "DrawObjects", 1, 0); }
int l_draw_quad(lua_State* L) { return make_draw_command(L, PassCommandKind::DrawQuad, "DrawQuad", 1, 2); }
int l_draw_particles(lua_State* L) { return make_draw_command(L, PassCommandKind::DrawParticles, "DrawParticles", 1, 0); }
int l_draw_reflections(lua_State* L) { return make_draw_command(L, PassCommandKind::DrawReflections, "DrawReflections", 1, 0); }
int l_blit(lua_State* L) { return make_draw_command(L, PassCommandKind::Blit, "Blit", 0, 0); }
int l_downsample(lua_State* L) { return make_draw_command(L, PassCommandKind::DownsampleColorBuffer, "DownsampleColorBuffer", 0, 0); }

int l_set_current_scene(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    c->currentScene = int(luaL_optnumber(L, 1, 0));
    PassCommand cmd;
    cmd.kind = PassCommandKind::SetCurrentScene;
    cmd.name = "SetCurrentScene";
    cmd.args.push_back(value_repr(L, 1));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_error_log(lua_State* L) {
    const char* msg = luaL_optstring(L, 1, "");
    std::fprintf(stderr, "[sds] ErrorLog: %s\n", msg);
    return 0;
}

int l_connect_signal(lua_State* L) {
    // UI signals are stored only; the headless runtime never shows a UI.
    (void)L;
    return 0;
}

int l_set_override_wireframe(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    PassCommand cmd;
    cmd.kind = PassCommandKind::Other;
    cmd.name = "SetOverrideWireframeShader";
    cmd.shader = luaL_optstring(L, 1, "");
    c->graph.command(std::move(cmd));
    return 0;
}

int l_get_reflection_plane(lua_State* L) {
    const glm::vec3 p = ctx_of(L)->reflectionPlane;
    const float v[4] = {p.x, p.y, p.z, 0.0f};
    push_vector(L, v, 4);
    return 1;
}

int l_point_plane_dist(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_getfield(L, 1, "x"); lua_getfield(L, 1, "y"); lua_getfield(L, 1, "z");
    lua_getfield(L, 2, "x"); lua_getfield(L, 2, "y"); lua_getfield(L, 2, "z"); lua_getfield(L, 2, "w");
    double d = lua_tonumber(L, -7) * lua_tonumber(L, -4) +
               lua_tonumber(L, -6) * lua_tonumber(L, -3) +
               lua_tonumber(L, -5) * lua_tonumber(L, -2) +
               lua_tonumber(L, -1);
    lua_pushnumber(L, d);
    return 1;
}

int l_point_point_dist(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_getfield(L, 1, "x"); lua_getfield(L, 1, "y"); lua_getfield(L, 1, "z");
    lua_getfield(L, 2, "x"); lua_getfield(L, 2, "y"); lua_getfield(L, 2, "z");
    double dx = lua_tonumber(L, -6) - lua_tonumber(L, -3);
    double dy = lua_tonumber(L, -5) - lua_tonumber(L, -2);
    double dz = lua_tonumber(L, -4) - lua_tonumber(L, -1);
    lua_pushnumber(L, std::sqrt(dx * dx + dy * dy + dz * dz));
    return 1;
}

int l_bounding_sphere_center(lua_State* L) {
    const glm::vec3 p = ctx_of(L)->cameraPosition;
    const float v[3] = {p.x, p.y, p.z};
    push_vector(L, v, 3);
    return 1;
}

int l_animation_frame(lua_State* L) { lua_pushnumber(L, 0.0); return 1; }
int l_in_view(lua_State* L) { lua_pushboolean(L, 1); return 1; }
int l_find_key_frame(lua_State* L) {
    // FindKeyFrame(frame, keyFrameTable): linear search on numeric entries.
    double frame = luaL_checknumber(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    int n = int(lua_objlen(L, 2));
    for (int i = 1; i <= n; ++i) {
        lua_rawgeti(L, 2, i);
        if (lua_istable(L, -1)) {
            lua_getfield(L, -1, "frame");
            double f = lua_tonumber(L, -1);
            lua_pop(L, 1);
            if (frame <= f) { return 1; }
        }
        lua_pop(L, 1);
    }
    lua_pushnil(L);
    return 1;
}

int l_generic_command(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    const char* name = lua_tostring(L, lua_upvalueindex(2));
    PassCommand cmd;
    cmd.kind = PassCommandKind::Other;
    cmd.name = name ? name : "?";
    for (int i = 1; i <= lua_gettop(L); ++i) cmd.args.push_back(value_repr(L, i));
    c->graph.command(std::move(cmd));
    return 0;
}

int l_unknown_api(lua_State* L) {
    ScriptContext* c = ctx_of(L);
    const char* name = lua_tostring(L, lua_upvalueindex(2));
    std::string repr = std::string(name ? name : "?") + "(" + args_repr(L) + ")";
    if (c->recordUnknownUnique(repr))
        std::fprintf(stderr, "[sds] unimplemented Sushi API: %s\n", repr.c_str());
    return 0;
}

void set_const(lua_State* L, const char* name, double v) { lua_pushnumber(L, v); lua_setglobal(L, name); }
void set_string(lua_State* L, const char* name, const char* v) { lua_pushstring(L, v); lua_setglobal(L, name); }

}  // namespace

void registerBindings(lua_State* L, ScriptContext* ctx) {
    luaL_newmetatable(L, "sds.matrix");
    lua_pushcfunction(L, l_matrix_index);
    lua_setfield(L, -2, "__index");
    lua_pop(L, 1);

    luaL_newmetatable(L, "sds.ui");
    lua_pushcfunction(L, l_ui_index);
    lua_setfield(L, -2, "__index");
    lua_pop(L, 1);

    lua_newtable(L); lua_pushcfunction(L, l_vector3_new); lua_setfield(L, -2, "new"); lua_setglobal(L, "AtiVector3");
    lua_newtable(L); lua_pushcfunction(L, l_vector4_new); lua_setfield(L, -2, "new"); lua_setglobal(L, "AtiVector4");
    lua_newtable(L); lua_pushcfunction(L, l_matrix_new); lua_setfield(L, -2, "new"); lua_setglobal(L, "AtiMatrix");

    const char* uiTypes[] = {"UISlidingFrame", "UISlider", "UIColorPicker", "UIPushButton", "UILabel"};
    for (const char* t : uiTypes) register_ui(L, t);
    reg(L, ctx, "CreateUILabel", l_create_ui_label);

    lua_newtable(L); lua_setglobal(L, "shaderParam");
    lua_newtable(L); lua_setglobal(L, "currentLights");

    reg(L, ctx, "GetScreenWidth", l_get_screen_width);
    reg(L, ctx, "GetScreenHeight", l_get_screen_height);
    reg(L, ctx, "GetCurrentWorldTime", l_get_world_time);
    reg(L, ctx, "GetCurrentCameraIndex", l_get_camera_index);
    reg(L, ctx, "GetCurrentCameraPosition", l_get_camera_position);
    reg(L, ctx, "IsManualCameraCurrent", l_is_manual_camera);
    reg(L, ctx, "IsCameraOnFlyPath", l_is_camera_on_fly_path);
    reg(L, ctx, "GetMatrixView", l_get_matrix_view);

    reg(L, ctx, "CreateColorBuffer", l_create_color_buffer);
    reg(L, ctx, "CreateZBuffer", l_create_z_buffer);
    reg(L, ctx, "SetRenderTarget", l_set_render_target);
    reg(L, ctx, "SetViewport", l_set_viewport);
    reg(L, ctx, "SetViewportAbsolute", l_set_viewport_absolute);
    reg(L, ctx, "SetScissor", l_set_scissor);
    reg(L, ctx, "SetClearColor", l_set_clear_color);
    reg(L, ctx, "SetClearZ", l_set_clear_z);
    reg(L, ctx, "Clear", l_clear);
    reg(L, ctx, "SetProjectionBasedOnViewport", l_set_projection);

    reg(L, ctx, "DrawScene", l_draw_scene);
    reg(L, ctx, "DrawObjects", l_draw_objects);
    reg(L, ctx, "DrawQuad", l_draw_quad);
    reg(L, ctx, "DrawParticles", l_draw_particles);
    reg(L, ctx, "DrawReflections", l_draw_reflections);
    reg(L, ctx, "Blit", l_blit);
    reg(L, ctx, "DownsampleColorBuffer", l_downsample);
    reg(L, ctx, "SetCurrentScene", l_set_current_scene);

    reg(L, ctx, "ErrorLog", l_error_log);
    reg(L, ctx, "ConnectSignal", l_connect_signal);
    reg(L, ctx, "SetOverrideWireframeShader", l_set_override_wireframe);
    reg(L, ctx, "GetReflectionPlane", l_get_reflection_plane);
    reg(L, ctx, "PointPlaneDist", l_point_plane_dist);
    reg(L, ctx, "PointPointDist", l_point_point_dist);
    reg(L, ctx, "GetBoundingSphereCenter", l_bounding_sphere_center);
    reg(L, ctx, "GetCurrentAnimationFrame", l_animation_frame);
    reg(L, ctx, "IsObjectInViewFrustum", l_in_view);
    reg(L, ctx, "FindKeyFrame", l_find_key_frame);
    reg(L, ctx, "AtiVector3ToString", l_vector3_tostring);
    reg(L, ctx, "AtiVector4ToString", l_vector4_tostring);

    // Drawing/state commands with no renderer-side effect yet are recorded in
    // the pass graph instead of being dropped silently.
    const char* commands[] = {
        "DrawText", "SetTextSize", "SetTextColor", "SetTextShader", "DrawOutlineAroundViewport",
        "EnableWireframeOverlay", "UpdateLightningParams", "RenderShadowMap", "SetSpotLightCamera",
        "SetClipPlaneEnable", "SetClipPlanesFromLight", "CreateRenderableCubemap",
        "SetCubemapRenderTarget", "SetWorldSpaceCubemapCamera", "RenderLightShaft",
        "RenderGlow", "RenderRipples", "RenderDropletStreakingSim", "RenderBrightReflectionCubemaps",
        "RenderReflectiveSurfaces", "RenderReflectiveGlass", "RenderRooftopReflections",
        "RenderGirlTextureLighting", "RenderGirlTextureLightingInterior", "RenderGirlTextureLightingMouth",
        "RenderKingpinTextureLighting", "RenderKingpinTextureLightingInterior", "RenderKingpinTextureLightingExtRefl",
        "DrawCubemapFace", "DrawCubemapToBackBuffer", "DrawGlow", "DrawLensFlare", "DrawEnvironment",
        "DrawWaterSimulation", "DrawDropletSimVisualization", "DrawTaxiVisualization", "DrawWireframe",
        "DrawSplitNormalMapping", "DrawSplitOffsetLimit", "DrawPOMVersusGeometry", "DrawLODVisualization",
        "DrawLODVisualization2", "DrawFrameSSSplit", "DrawFrameISplit", "DrawFramePostProcessed",
        "DrawFrameMouth", "DrawFrameDoor", "DrawFrameInterior", "DrawFrameExtRefl2", "DrawFrameExtRefl",
        "DrawFrameExterior", "DrawFrameATILogo", "DrawShadowObjects", "RenderDepthOnly", "SetCubemapRenderTarget",
    };
    for (const char* name : commands) {
        lua_pushlightuserdata(L, ctx);
        lua_pushstring(L, name);
        lua_pushcclosure(L, l_generic_command, 2);
        lua_setglobal(L, name);
    }

    set_const(L, "TRUE", 1); set_const(L, "FALSE", 0);
    set_const(L, "BUFFER_FORMAT_RGBA", 1);
    set_const(L, "BUFFER_FORMAT_1010102", 2);
    set_const(L, "BUFFER_FORMAT_16161616", 3);
    set_const(L, "BUFFER_FORMAT_1616", 4);
    set_const(L, "UI_SIGNAL_VALUE_CHANGED", 1);
    set_const(L, "UI_SIGNAL_CLICKED", 2);
    set_string(L, "Nothing", "Nothing");
    set_string(L, "ForceDraw", "ForceDraw");
    set_string(L, "NoImplicitClear", "NoImplicitClear");
    set_string(L, "Stencil", "Stencil");
    set_string(L, "Z", "Z");
    set_string(L, "Color", "Color");
    set_string(L, "Src", "Src");
    set_string(L, "Dst", "Dst");
    set_string(L, "One", "One");
    set_string(L, "Zero", "Zero");
    set_string(L, "SrcAlpha", "SrcAlpha");
    set_string(L, "InvSrcAlpha", "InvSrcAlpha");
    set_string(L, "Add", "Add");
    set_string(L, "AutoMipgen", "AutoMipgen");
    set_string(L, "Objects", "Objects");
}

void registerCallLoggers(lua_State* L, ScriptContext* ctx, const std::string& scriptText) {
    std::set<std::string> names;
    const size_t n = scriptText.size();
    for (size_t i = 0; i < n; ++i) {
        char c = scriptText[i];
        if (!(std::isalpha((unsigned char)c) || c == '_')) continue;
        size_t start = i;
        while (i < n && (std::isalnum((unsigned char)scriptText[i]) || scriptText[i] == '_')) ++i;
        std::string id = scriptText.substr(start, i - start);
        size_t j = i;
        while (j < n && (scriptText[j] == ' ' || scriptText[j] == '\t')) ++j;
        if (j >= n || scriptText[j] != '(') continue;
        // Only global calls: not obj:method or table.field.
        size_t p = start;
        while (p > 0 && (scriptText[p - 1] == ' ' || scriptText[p - 1] == '\t')) --p;
        if (p > 0 && (scriptText[p - 1] == '.' || scriptText[p - 1] == ':')) continue;
        names.insert(id);
    }
    static const char* keywords[] = {
        "if", "then", "else", "elseif", "end", "for", "while", "do", "repeat", "until",
        "function", "local", "return", "break", "in", "and", "or", "not", "nil", "true", "false",
    };
    for (const std::string& name : names) {
        bool keyword = false;
        for (const char* k : keywords) if (name == k) { keyword = true; break; }
        if (keyword) continue;
        lua_getglobal(L, name.c_str());
        bool exists = !lua_isnil(L, -1);
        lua_pop(L, 1);
        if (exists) continue;
        lua_pushlightuserdata(L, ctx);
        lua_pushstring(L, name.c_str());
        lua_pushcclosure(L, l_unknown_api, 2);
        lua_setglobal(L, name.c_str());
    }
}

void syncShaderParams(lua_State* L, ScriptContext* ctx) {
    ctx->params.clear();
    lua_getglobal(L, "shaderParam");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return; }
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        // key at -2, value at -1
        if (lua_isstring(L, -2)) {
            const char* key = lua_tostring(L, -2);
            if (lua_istable(L, -1)) {
                static const char* fields[] = {"x", "y", "z", "w"};
                float v[4] = {0, 0, 0, 0};
                int count = 0;
                for (int i = 0; i < 4; ++i) {
                    lua_getfield(L, -1, fields[i]);
                    if (lua_isnumber(L, -1)) { v[i] = float(lua_tonumber(L, -1)); count = i + 1; }
                    lua_pop(L, 1);
                }
                if (count > 0) ctx->params.set(key, v, count);
            } else if (lua_isnumber(L, -1)) {
                ctx->params.setNumber(key, float(lua_tonumber(L, -1)));
            }
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

}  // namespace sushi::sds
