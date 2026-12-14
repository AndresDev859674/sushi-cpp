#pragma once

#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "archive.hpp"
#include "sds_bindings.hpp"

namespace sushi::sds {

// Real Lua 5.1 runtime for Sushi `.sds` scripts, with Sushi native bindings and
// a recorded render graph of the FBO/pass commands the script requests.
class Runtime {
public:
    Runtime();
    ~Runtime();
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    bool open(int screenWidth, int screenHeight, std::string& err);

    // Read `scriptPath` from the archive, expand #includes, and execute it.
    bool runScript(Archive& archive, const std::string& scriptPath, std::string& err);

    // Call a global Lua function (for example Initialize or DrawNormal).
    bool call(const std::string& function, const std::vector<std::string>& stringArgs, std::string& err);

    // Clear the per-frame pass commands while keeping the created targets.
    void beginFrame();
    bool hasFunction(const std::string& function) const;

    void setWorldTime(double t);
    void setViewMatrix(const glm::mat4& m);
    void setCameraPosition(const glm::vec3& p);

    const ScriptParams& params() const;
    const RenderGraph& graph() const;
    const std::vector<std::string>& unknownCalls() const;
    ScriptContext& context();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace sushi::sds
