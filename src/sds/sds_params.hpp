#pragma once

#include <array>
#include <map>
#include <string>

#include <glm/glm.hpp>

namespace sushi::sds {

// Values mirrored from the script `shaderParam` table. Vectors keep up to four
// components; scalar entries keep one. The renderer reads these instead of
// hardcoding per-demo fog/HDR constants.
class ScriptParams {
public:
    void set(const std::string& name, const float* v, int count);
    void setNumber(const std::string& name, float v);

    bool get(const std::string& name, float* out, int count) const;
    glm::vec4 vec4(const std::string& name, const glm::vec4& fallback) const;
    glm::vec3 vec3(const std::string& name, const glm::vec3& fallback) const;
    float number(const std::string& name, float fallback) const;

    const std::map<std::string, std::array<float, 4>>& values() const { return values_; }
    const std::map<std::string, int>& widths() const { return widths_; }
    void clear();

private:
    std::map<std::string, std::array<float, 4>> values_;
    std::map<std::string, int> widths_;
};

}  // namespace sushi::sds
