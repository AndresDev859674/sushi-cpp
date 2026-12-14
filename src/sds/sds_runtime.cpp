#include "sds_runtime.hpp"

#include <cstdlib>
#include <cstring>

#include "sds_lua.h"
#include "sds_preprocess.h"

namespace sushi::sds {

struct Runtime::Impl {
    SdsLua* lua = nullptr;
    ScriptContext ctx;
    int includeDepth = 0;
};

namespace {

struct IncludeCtx {
    Archive* archive = nullptr;
    Runtime* runtime = nullptr;
    std::string baseDir;
    std::string error;
};

int include_from_archive(const char* name, char** text, size_t* len, void* user) {
    IncludeCtx* c = static_cast<IncludeCtx*>(user);
    if (!c || !c->archive || !c->runtime || !name) return -1;
    const std::string candidates[] = {
        c->baseDir.empty() ? std::string(name) : c->baseDir + "/" + name,
        std::string("Scripts/") + name,
        std::string(name),
    };
    for (const std::string& path : candidates) {
        if (!c->archive->contains(path)) continue;
        // The original engine loads an included file as its own script and
        // runs its Initialize before continuing with the parent file.
        std::string err;
        if (!c->runtime->runScript(*c->archive, path, err)) {
            c->error = err;
            return -1;
        }
        char* empty = static_cast<char*>(std::malloc(1));
        if (!empty) return -1;
        empty[0] = '\0';
        *text = empty;
        *len = 0;
        return 0;
    }
    c->error = std::string("cannot resolve #include \"") + name + "\"";
    return -1;
}

std::string dir_name(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

bool remove_global(lua_State* L, const char* name) {
    lua_pushnil(L);
    lua_setglobal(L, name);
    return true;
}

bool has_global_function(lua_State* L, const char* name) {
    lua_getglobal(L, name);
    bool yes = lua_isfunction(L, -1);
    lua_pop(L, 1);
    return yes;
}

}  // namespace

Runtime::Runtime() : impl_(new Impl()) {}
Runtime::~Runtime() {
    if (impl_ && impl_->lua) sds_lua_close(impl_->lua);
}

bool Runtime::open(int screenWidth, int screenHeight, std::string& err) {
    if (impl_->lua) return true;
    impl_->lua = sds_lua_open();
    if (!impl_->lua) { err = "cannot create Lua state"; return false; }
    impl_->ctx.screenWidth = screenWidth;
    impl_->ctx.screenHeight = screenHeight;
    lua_State* L = sds_lua_state(impl_->lua);
    registerBindings(L, &impl_->ctx);
    return true;
}

bool Runtime::runScript(Archive& archive, const std::string& scriptPath, std::string& err) {
    if (!impl_->lua) { err = "Lua runtime is not open"; return false; }
    if (impl_->includeDepth > 16) { err = "#include nesting too deep"; return false; }

    std::vector<uint8_t> data;
    if (!archive.read(scriptPath, data)) { err = "script not found: " + scriptPath; return false; }

    IncludeCtx inc;
    inc.archive = &archive;
    inc.runtime = this;
    inc.baseDir = dir_name(scriptPath);

    char* source = nullptr;
    size_t sourceLen = 0;
    char perr[512] = {0};
    ++impl_->includeDepth;
    const int rc = sds_preprocess(reinterpret_cast<const char*>(data.data()), data.size(),
                                  include_from_archive, &inc, &source, &sourceLen, perr, sizeof perr);
    --impl_->includeDepth;
    if (rc != 0) {
        err = scriptPath + ": " + (inc.error.empty() ? perr : inc.error);
        return false;
    }

    lua_State* L = sds_lua_state(impl_->lua);
    registerCallLoggers(L, &impl_->ctx, std::string(source, sourceLen));

    // Match the original loader: a file only sees its own Initialize.
    remove_global(L, "Initialize");

    bool ok = sds_lua_load(impl_->lua, scriptPath.c_str(), source, sourceLen) == 0 &&
              sds_lua_pcall(impl_->lua, 0, 0) == 0;
    if (!ok) {
        err = scriptPath + ": " + sds_lua_last_error(impl_->lua);
        std::free(source);
        return false;
    }
    std::free(source);

    if (has_global_function(L, "Initialize")) {
        std::string initErr;
        if (!call("Initialize", {}, initErr)) {
            err = scriptPath + ": " + initErr;
            return false;
        }
        remove_global(L, "Initialize");
    }
    syncShaderParams(L, &impl_->ctx);
    return true;
}

bool Runtime::call(const std::string& function, const std::vector<std::string>& stringArgs, std::string& err) {
    if (!impl_->lua) { err = "Lua runtime is not open"; return false; }
    lua_State* L = sds_lua_state(impl_->lua);
    lua_getglobal(L, function.c_str());
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        err = "script function not found: " + function;
        return false;
    }
    for (const std::string& a : stringArgs) {
        // Convenience literals so callers can pass booleans without a C++ variant type.
        if (a == "true") lua_pushboolean(L, 1);
        else if (a == "false") lua_pushboolean(L, 0);
        else if (a == "nil") lua_pushnil(L);
        else lua_pushstring(L, a.c_str());
    }
    if (sds_lua_pcall(impl_->lua, int(stringArgs.size()), 0) != 0) {
        err = function + ": " + sds_lua_last_error(impl_->lua);
        return false;
    }
    syncShaderParams(L, &impl_->ctx);
    return true;
}

void Runtime::beginFrame() {
    if (impl_) impl_->ctx.graph.clearCommands();
}

bool Runtime::hasFunction(const std::string& function) const {
    if (!impl_ || !impl_->lua) return false;
    lua_State* L = sds_lua_state(impl_->lua);
    if (!L) return false;
    lua_getglobal(L, function.c_str());
    bool yes = lua_isfunction(L, -1);
    lua_pop(L, 1);
    return yes;
}

void Runtime::setWorldTime(double t) { impl_->ctx.worldTime = t; }void Runtime::setViewMatrix(const glm::mat4& m) { impl_->ctx.viewMatrix = m; }
void Runtime::setCameraPosition(const glm::vec3& p) { impl_->ctx.cameraPosition = p; }

const ScriptParams& Runtime::params() const { return impl_->ctx.params; }
const RenderGraph& Runtime::graph() const { return impl_->ctx.graph; }
const std::vector<std::string>& Runtime::unknownCalls() const { return impl_->ctx.unknownCalls; }
ScriptContext& Runtime::context() { return impl_->ctx; }

}  // namespace sushi::sds
