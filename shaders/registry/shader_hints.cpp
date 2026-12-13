#include "shader_hints.hpp"

#include <cstdio>
#include <cstdint>
#include <vector>

#include "shader_name.hpp"

namespace sushi::shaders {

ShaderHints readShaderHints(Archive& arc, const std::string& shaderName) {
    ShaderHints h;
    if (shaderName.empty()) return h;

    std::vector<uint8_t> data;
    const std::string path = shaderName;
    if (!arc.read("Shaders/" + path, data)) {
        // Some mesh records store only the leaf name; try that too.
        const std::string base = baseName(path);
        if (!arc.read("Shaders/" + base, data)) return h;
    }

    h.loaded = true;
    const std::string text(data.begin(), data.end());
    const std::string lt = lower(text);
    if (lt.find("trans true") != std::string::npos) h.trans = true;
    if (lt.find("blend true") != std::string::npos) h.alphaBlend = true;
    if (lt.find("dst(one)") != std::string::npos || lt.find("dest(one)") != std::string::npos) h.additive = true;
    if (lt.find("write(false)") != std::string::npos && lt.find("z ") != std::string::npos) h.noZWrite = true;
    std::fprintf(stderr, "[dynamic] shader %s: trans=%d blend=%d additive=%d noZWrite=%d\n",
                 shaderName.c_str(), h.trans, h.alphaBlend, h.additive, h.noZWrite);
    return h;
}

}  // namespace sushi::shaders
