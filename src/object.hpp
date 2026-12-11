#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "mesh.hpp"
#include "texture.hpp"

namespace sushi {

// `.so2` object.
struct Object {
    SceneVersion version = SceneVersion::V21;
    uint32_t flags = 0;
    std::vector<SushiTexture> textures;
    std::vector<Mesh> meshes;
    std::vector<uint8_t> bounds;  // 0x28
    // v21 extra blocks; read + skipped
    struct Blocks {
        uint32_t rawId = 0;
        std::vector<std::pair<uint32_t, std::vector<uint8_t>>> blocks;
    };
    std::vector<Blocks> blocks;
};

constexpr const char* kObjectSolMagic = "SOL RUN00 v00.02.01";
constexpr const char* kMaterialV18 = "* ATI Sushi 2.0 Material v18 *";
constexpr const char* kMaterialV21 = "* ATI Sushi 2.0 Material v21 *";
constexpr uint32_t kBlocksFlag = 0x200000;  // v21: data blocks follow

Object readObject(const std::vector<uint8_t>& data);
bool isObject(const std::vector<uint8_t>& data);

// `.so2` or `.sa2` style blocks (kind + bytes), shared reader.
std::vector<Object::Blocks> readBlocks(Reader& r);

}  // namespace sushi
