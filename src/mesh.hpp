#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "scene.hpp"
#include "shader_header.hpp"

namespace sushi {

struct VertexBuffer {
    std::vector<uint8_t> raw;  // 0x18
    uint32_t stride = 0;       // +8
    uint32_t count = 0;        // +12
    std::vector<uint8_t> data; // stride * count
};

struct IndexBuffer {
    std::vector<uint8_t> raw;  // 0x10
    std::vector<uint32_t> indices;
    bool wide = false;         // 32-bit in file
};

struct Command { uint32_t op = 0, a = 0, b = 0, c = 0; };

struct StreamArray {
    std::vector<uint8_t> raw;  // 0x1c
    uint32_t frame = 0;        // +0  (int32; -1 none)
    std::vector<uint32_t> vertexBuffers;  // n
    std::vector<uint32_t> offsets;        // n  (index buffer ids per map slot)
    uint32_t commands = 0;     // +0x10
    std::vector<uint32_t> tail;  // +0x14 count
};

struct MeshParam {
    std::vector<uint8_t> raw;  // 0x50
    std::string name;
    std::vector<Edited> values;
};

struct Mesh {
    std::vector<uint8_t> raw;  // 200
    std::string shader;        // +4
    ShaderHeader header;
    std::vector<float> frameKeys;        // nframes, seconds to next shape frame
    // frames[frame][stream]
    std::vector<std::vector<VertexBuffer>> frames;
    std::vector<IndexBuffer> indexBuffers;
    std::vector<std::vector<Command>> commands;  // lists of 16-byte commands
    std::vector<StreamArray> streamArrays;
    std::vector<std::vector<uint32_t>> streamMaps;  // per stream-map list of stream ids
    std::vector<MeshParam> params;

    uint32_t flags() const { return raw.empty() ? 0 : Reader::u32_at(raw.data(), 0); }
};

std::vector<Mesh> readMeshes(Reader& r);
Mesh readMesh(Reader& r);

// Element scanning helpers matching sushi-engine layout():
struct AttrInfo {
    std::string name;   // semantic name
    uint32_t index = 0;
    uint32_t kind;      // element kind in file
    uint32_t onDisk = 0;
    uint32_t inMem = 0;
    uint32_t offset = 0;  // offset in a widened in-memory vertex
};

struct StreamLayout {
    uint32_t stride = 0;
    std::vector<AttrInfo> elements;  // name,index,kind,offset(in-memory)
};

StreamLayout streamLayout(const ShaderHeader& h, size_t stream);
// Convert a raw vertex stream (on-disk kinds) to in-memory layout incl. dec3n widening.
std::vector<uint8_t> widenVertices(const ShaderHeader& h, size_t stream, uint32_t strideOnDisk, const std::vector<uint8_t>& data);

}  // namespace sushi
