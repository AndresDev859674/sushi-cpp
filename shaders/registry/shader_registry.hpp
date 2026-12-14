#pragma once

#include <string>

#include "shader_hints.hpp"
#include "shader_mode.hpp"

namespace sushi::shaders {

// Central lookup facade used by the renderer. It resolves a Sushi shader path
// to its backport mode plus the metadata that can be derived from its name.
struct ShaderClassification {
    ShaderMode mode = ShaderMode::Generic;
    bool bumpXyScale = false;
    bool fullBright = false;
};

// Transparency/additive flags inferred from exact shader leaf names. These are
// name heuristics only, kept here instead of hardcoded in renderer.cpp.
struct ShaderNameFlags {
    bool transparent = false;
    bool additive = false;
};

ShaderClassification classifyShader(const std::string& shaderName);
ShaderNameFlags shaderNameFlags(const std::string& shaderName);

// Modes whose pass states (alpha test, wireframe, blend) are read from the
// original shader source at runtime.
bool usesMaterialHints(ShaderMode mode);

// Shaders that only contribute to reflection targets (for example the
// bright-reflection blockers). They must not draw into the main color buffer.
bool isReflectionOnlyShader(const std::string& shaderName);

}  // namespace sushi::shaders
