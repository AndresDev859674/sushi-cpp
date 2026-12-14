#pragma once

#include <string>

#include "archive.hpp"

namespace sushi::shaders {

// Metadata read from a `.ssh`/`.shl` archive entry. This is intentionally not
// a transpiler: it only recognizes the small set of textual hints the renderer
// can act on today.
enum class BlendFactor : int {
    Zero,
    One,
    SrcAlpha,
    InvSrcAlpha,
    SrcColor,
    InvSrcColor,
    DestColor,
    InvDestColor,
    DestAlpha,
    InvDestAlpha,
    Unknown,
};

// Metadata read from a `.ssh`/`.shl` archive entry. This is intentionally not
// a transpiler: it only recognizes the small set of textual hints the renderer
// can act on today.
struct ShaderHints {
    bool loaded = false;
    bool trans = false;
    bool additive = false;
    bool alphaBlend = false;
    bool noZWrite = false;
    bool depthTest = true;
    bool blend = false;
    BlendFactor blendSrc = BlendFactor::One;
    BlendFactor blendDst = BlendFactor::Zero;
    bool alphaTest = false;
    float alphaRef = 0.0f;
    bool wireframe = false;
};

// Look up `shaderName` in the archive under `Shaders/` and extract hints.
// Missing entries return an unloaded ShaderHints; no shader is claimed as
// translated when only its metadata was found.
ShaderHints readShaderHints(Archive& arc, const std::string& shaderName, bool verbose = false);

}  // namespace sushi::shaders
