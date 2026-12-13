#include "shader_name.hpp"

#include <cctype>
#include <cstdint>

namespace sushi::shaders {

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    return s;
}

std::string baseName(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string trim(std::string s) {
    size_t a = s.find_first_not_of(" \t\"");
    size_t z = s.find_last_not_of(" \t\"");
    return a == std::string::npos ? "" : s.substr(a, z - a + 1);
}

}  // namespace sushi::shaders
