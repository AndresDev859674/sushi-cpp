#include "sds_params.hpp"

#include <algorithm>

namespace sushi::sds {

void ScriptParams::set(const std::string& name, const float* v, int count) {
    if (count < 1) count = 1;
    if (count > 4) count = 4;
    std::array<float, 4> a{0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < count; ++i) a[size_t(i)] = v ? v[i] : 0.0f;
    values_[name] = a;
    widths_[name] = count;
}

void ScriptParams::setNumber(const std::string& name, float v) { set(name, &v, 1); }

bool ScriptParams::get(const std::string& name, float* out, int count) const {
    auto it = values_.find(name);
    if (it == values_.end()) return false;
    int have = widths_.count(name) ? widths_.at(name) : 4;
    for (int i = 0; i < count; ++i) out[i] = i < have ? it->second[size_t(i)] : it->second[3];
    return true;
}

glm::vec4 ScriptParams::vec4(const std::string& name, const glm::vec4& fallback) const {
    float v[4];
    if (!get(name, v, 4)) return fallback;
    return glm::vec4(v[0], v[1], v[2], v[3]);
}

glm::vec3 ScriptParams::vec3(const std::string& name, const glm::vec3& fallback) const {
    float v[4];
    if (!get(name, v, 4)) return fallback;
    return glm::vec3(v[0], v[1], v[2]);
}

float ScriptParams::number(const std::string& name, float fallback) const {
    float v = 0.0f;
    return get(name, &v, 1) ? v : fallback;
}

void ScriptParams::clear() { values_.clear(); widths_.clear(); }

}  // namespace sushi::sds
