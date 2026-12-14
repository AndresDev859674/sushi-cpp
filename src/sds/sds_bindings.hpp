#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <lua.hpp>

#include "sds_params.hpp"
#include "sds_render_graph.hpp"

namespace sushi::sds {

// State shared by the native Sushi bindings for one script run.
struct ScriptContext {
    int screenWidth = 1024;
    int screenHeight = 768;
    double worldTime = 0.0;
    glm::mat4 viewMatrix{1.0f};
    glm::vec3 cameraPosition{0.0f};
    glm::vec3 reflectionPlane{0.0f, 1.0f, 0.0f};
    int cameraIndex = 0;
    bool manualCamera = false;
    bool cameraOnFlyPath = false;
    int currentScene = 0;

    ScriptParams params;
    RenderGraph graph;
    std::vector<std::string> unknownCalls;

    void recordUnknown(const std::string& text);
    bool recordUnknownUnique(const std::string& text);
};

// Register the Sushi API tables/functions that are actually implemented.
void registerBindings(lua_State* L, ScriptContext* ctx);

// Register logging fallbacks for global call names that appear in the script
// but have no binding. Nothing is silently ignored.
void registerCallLoggers(lua_State* L, ScriptContext* ctx, const std::string& scriptText);

// Copy the script `shaderParam` table into ctx->params.
void syncShaderParams(lua_State* L, ScriptContext* ctx);

}  // namespace sushi::sds
