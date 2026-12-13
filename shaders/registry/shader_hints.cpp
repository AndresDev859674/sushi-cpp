#include "shader_hints.hpp"

#include <cstdio>
#include <cstdint>
#include <sstream>
#include <vector>

#include "shader_name.hpp"

namespace sushi::shaders {

ShaderHints readShaderHints(Archive& arc, const std::string& shaderName, bool verbose) {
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

    // Pass states. These are the only states the renderer can act on today;
    // unsupported states are ignored rather than claimed as implemented.
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        const std::string s = lower(trim(line));
        if (s.rfind("alphatest", 0) == 0) {
            if (s.find("true") != std::string::npos) {
                std::istringstream toks(s);
                std::string kw, flag, compare;
                float value = 0.0f;
                toks >> kw >> flag;
                // The shipped shaders that actually test alpha spell out the
                // compare and reference value ("AlphaTest TRUE Greater 0").
                // A bare "AlphaTest TRUE" has no reference and is left off
                // rather than guessing a threshold.
                if (toks >> compare >> value) {
                    h.alphaTest = true;
                    h.alphaRef = value;
                }
            }
        } else if (s.rfind("fillmode", 0) == 0) {
            if (s.find("wireframe") != std::string::npos) h.wireframe = true;
        } else if (s.rfind("blend", 0) == 0) {
            if (s.find("true") != std::string::npos) {
                h.blend = true;
                if (s.find("src(srcalpha)") != std::string::npos &&
                    (s.find("dest(invsrcalpha)") != std::string::npos || s.find("dst(invsrcalpha)") != std::string::npos))
                    h.alphaBlend = true;
            }
        }
    }
    if (verbose)
        std::fprintf(stderr, "[shader] %s: trans=%d blend=%d additive=%d alphaTest=%d ref=%.3f wireframe=%d\n",
                     shaderName.c_str(), h.trans, h.blend, h.additive, h.alphaTest, h.alphaRef, h.wireframe);
    return h;
}

}  // namespace sushi::shaders
