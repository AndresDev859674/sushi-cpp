#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shader_header.hpp"

namespace sushi {

// Shader parameter artists edited (0x85 record), maybe over time. Kinds:
// 0 not edited, 1 integer, 2 number, 3 vector; 5 to 7 are the same over time.
struct Edited {
    std::vector<uint8_t> raw;  // 0x85 on-disk record
    std::string name;
    int32_t kind = 0;
    std::vector<float> values;  // 4 values, or n*(1|4) + ... when animated
    std::vector<float> gaps;    // seconds from each value to the next; last one means nothing
    float duration = 0.0f;      // seconds after which the values repeat
    uint32_t paramNameSlot = 0;

    static Edited fixed(std::string name, float v[4]);
    static Edited readKeys(Reader& r, const uint8_t* raw);
    // The value at a time, or nothing if the shader's own applies.
    bool at(float time, float out[4]) const;
};

struct Cell {
    std::vector<uint8_t> raw;  // 0x11a
    std::vector<uint32_t> listEe;
    std::vector<uint32_t> listFe;
    std::vector<uint32_t> list106;
    std::vector<std::vector<uint8_t>> table10e;  // stride 0x644 (v21) / 0x32c (v18)
};

struct Item5 { uint32_t v[5]; };

struct Group {
    std::vector<uint8_t> raw;  // 0x14
    std::vector<Item5> items;
};

struct GroupDrawItem { size_t draw; size_t vertexBuffer; uint32_t start; uint32_t count; };

struct Visibility {
    std::vector<Group> groups;
    std::vector<uint32_t> list1;
    std::vector<uint32_t> list2;
};

struct ChunkStream {
    std::vector<uint8_t> raw;  // 0x46
    std::vector<std::vector<uint8_t>> elements;  // 0x18 element records
    // Per sub-list: vertex buffers (0x18 record + bytes).
    std::vector<std::vector<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>>> buffers;

    struct Attribute { int semantic; uint32_t offset; uint32_t size; };
    enum Semantic { SemOther = 0, SemPosition = 1, SemNormal = 2, SemUv = 7, SemVertexLight = 10, SemBaseColor = 14 };
    std::vector<Attribute> attributes() const;
    uint32_t stride() const;
    int indexBufferOf(size_t i) const;  // which index buffer paired with vertex buffer i; -1 none
};

struct Chunk {
    std::vector<uint8_t> raw;  // 0x20
    std::vector<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>> decls;
    std::vector<ChunkStream> streams;
    std::vector<std::pair<std::vector<uint8_t>, std::vector<uint32_t>>> indices;  // rec + values
    std::vector<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>> maps;
};

struct Geometry {
    std::vector<uint8_t> raw;  // 0x31
    Chunk chunk;
    std::vector<std::vector<uint8_t>> table25;  // 0x644 (v21) / 0x32c (v18)
    bool transparent() const { return raw[0] == 1; }
    size_t shader() const { return raw.empty() ? 0 : size_t(Reader::u32_at(raw.data(), 1)); }
};

struct Draw {
    std::vector<uint8_t> raw;  // 0x12c
    std::vector<Edited> params;
    std::vector<std::vector<uint8_t>> table120;
    size_t geometry() const { return size_t(Reader::u32_at(raw.data(), 0)); }
    // Scene texture index bound to shader texture slot `slot`, -1 none.
    long texture(size_t slot) const;
    // FastRT lights affecting this draw, in shader order.
    std::vector<size_t> lights() const;
};

struct Light {
    std::vector<uint8_t> raw;  // 0x1c5
    std::vector<std::vector<uint8_t>> table4b;
    Visibility a;
    Visibility b;
    std::vector<std::vector<uint8_t>> table1b9;
};

struct ShaderRec {
    std::vector<uint8_t> raw;  // 0x90; name at +0
    ShaderHeader header;
    std::vector<std::vector<uint8_t>> table88;  // 0x91
};

struct Mirror {
    std::vector<uint8_t> raw;  // 0x290
    Visibility sets[3];
};

struct ParticleDraw {
    std::vector<uint8_t> raw;  // 0x40e
    ShaderHeader header;
    std::vector<Edited> params;
};

enum class SceneVersion { V18, V21 };

struct Scene {
    SceneVersion version = SceneVersion::V21;
    std::vector<uint8_t> header;   // 0x19a
    std::vector<std::vector<uint8_t>> font;
    std::vector<std::vector<uint8_t>> materials98;  // 0x98
    std::vector<Cell> cells;
    std::vector<Group> groups;
    std::vector<uint32_t> listBe;
    std::vector<uint32_t> listC6;
    std::vector<Geometry> geometry;
    std::vector<Draw> draws;
    std::vector<Light> lights;
    // textures
    std::vector<std::vector<uint8_t>> table112;  // 0x24
    std::vector<std::vector<uint8_t>> table18a;
    std::vector<std::vector<uint8_t>> table192;
    std::vector<ParticleDraw> particles;
    // actual scene textures are read separately into texture records
    // (they carry texels; see texture.hpp); scene keeps raw records + texels here.
    // We keep parsed SushiTexture list in renderer instead.
};

// Raw scene texture records + texels inside a scene file; parsed separately.
struct RawTextureEntry {
    std::vector<uint8_t> raw;  // 0x1ed
    std::vector<uint8_t> texels;
};

struct SceneFile {
    Scene scene;
    std::vector<RawTextureEntry> textures;    // scene textures
    std::vector<ShaderRec> shaders;
    std::vector<Mirror> mirrors;
    std::vector<RawTextureEntry> textures182;
};

SceneFile readScene(const std::vector<uint8_t>& data, bool globals = false);
SceneFile readSceneFile(const std::vector<uint8_t>& data);  // auto v18/v21 scene (not globals)
SceneFile readGlobals(const std::vector<uint8_t>& data);

}  // namespace sushi
