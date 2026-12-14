#include "shader_registry.hpp"

#include "shader_name.hpp"

namespace sushi::shaders {

ShaderClassification classifyShader(const std::string& shaderName) {
    ShaderClassification c;
    c.mode = shaderModeForName(shaderName);
    c.bumpXyScale = shaderUsesBumpXyScale(shaderName);
    c.fullBright = c.mode == ShaderMode::FullBright || c.mode == ShaderMode::GasSignFullBright;
    return c;
}

ShaderNameFlags shaderNameFlags(const std::string& shaderName) {
    ShaderNameFlags f;
    const std::string n = lower(shaderName);
    if (n.find("qlogo.ssh") != std::string::npos || n.find("ostrings_am.ssh") != std::string::npos)
        f.transparent = true;
    if (n.find("marimbaglow") != std::string::npos) {
        f.transparent = true;
        f.additive = true;
    }
    return f;
}

bool usesMaterialHints(ShaderMode mode) {
    switch (mode) {
        case ShaderMode::WireFrame:
        case ShaderMode::ToyShopBase:
        case ShaderMode::ToyShopPuddles:
        case ShaderMode::ToyShopSidewalk:
            return true;
        default:
            return false;
    }
}

bool isReflectionOnlyShader(const std::string& shaderName) {
    const std::string n = lower(baseName(shaderName));
    // oBrightReflectBlockerSk.ssh writes zero color; its only purpose is to
    // occlude the reflection render target.
    return n.find("blocker") != std::string::npos;
}

}  // namespace sushi::shaders
