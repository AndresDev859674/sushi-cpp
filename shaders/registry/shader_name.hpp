#pragma once

#include <string>

namespace sushi::shaders {

// Shader archive paths use either '/' or '\\' and mixed case. These helpers
// normalize them exactly the way the renderer's original lookup did.
std::string lower(std::string s);
std::string baseName(const std::string& path);
std::string trim(std::string s);

}  // namespace sushi::shaders
