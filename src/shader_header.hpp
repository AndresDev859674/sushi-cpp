#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "reader.hpp"

namespace sushi {

// Compiled shader header embedded in meshes and scenes (0x460710).
struct Element {
    std::string source;
    uint32_t kind = 0;   // 0-3 float1-4, 4 D3DCOLOR, 5 ubyte4, 10 short4n, 14 dec3n; chimp also 7/12/16
    uint32_t usage = 0;  // vertex register class; see semantic()
    uint8_t usageIndex = 0;

    uint32_t ty() const { return kind; }
    size_t onDiskSize() const;   // bytes in file
    size_t inMemSize() const;    // bytes after loading
    // Semantic name as used by dcl_*, with its index.
    std::pair<std::string, uint32_t> semantic() const;
};

struct Stream {
    std::string name;
    std::string usage;
    std::vector<Element> elements;
    uint32_t unk30 = 0;
    uint32_t unk34 = 0;
};

struct ShaderHeader {
    std::vector<std::pair<std::string, std::string>> misc;
    std::vector<Stream> streams;
    std::vector<std::pair<std::string, std::vector<uint32_t>>> streamMaps;
    std::vector<std::pair<std::string, std::string>> textures;

    const Element* element(const std::string& sem, uint32_t index) const;
};

ShaderHeader readShaderHeader(Reader& r);

}  // namespace sushi
