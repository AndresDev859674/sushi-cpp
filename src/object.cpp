#include "object.hpp"

namespace sushi {

bool isObject(const std::vector<uint8_t>& data) { return data.size() >= 0x18; }

std::vector<Object::Blocks> readBlocks(Reader& r) {
    std::vector<Object::Blocks> out;
    size_t nblocks = r.count();
    out.reserve(nblocks);
    for (size_t i = 0; i < nblocks; ++i) {
        Object::Blocks b;
        b.rawId = r.u32();
        size_t n = r.count();
        b.blocks.reserve(n);
        for (size_t k = 0; k < n; ++k) {
            uint32_t kind = r.u32();
            size_t len = r.count();
            std::vector<uint8_t> body = r.vec(len);
            b.blocks.emplace_back(kind, std::move(body));
        }
        out.push_back(std::move(b));
    }
    return out;
}

Object readObject(const std::vector<uint8_t>& data) {
    // Detect v18 (0x24 magic) vs v21 (0x20 magic + flags).
    bool v18 = false;
    bool v21 = false;
    if (data.size() >= 0x18 + 0x24) {
        std::string m = Reader::cstr(data.data() + 0x18, 0x24);
        v18 = m == kMaterialV18;
    }
    if (data.size() >= 0x18 + 0x20) {
        std::string m = Reader::cstr(data.data() + 0x18, 0x20);
        v21 = m == kMaterialV21;
    }
    if (!v18 && !v21) throw Error("unknown object material version");

    Reader rr(data);
    rr.magic(0x18, kObjectSolMagic);
    Object o;
    o.version = v18 ? SceneVersion::V18 : SceneVersion::V21;
    if (v18) {
        rr.skip(0x24);
    } else {
        rr.skip(0x20);
        o.flags = rr.u32();
    }
    size_t ntex = rr.count();
    // texture records contiguous, then texel blobs in order
    std::vector<const uint8_t*> recs = rr.records(ntex, kTextureRecordSize);
    std::vector<SushiTexture> textures;
    textures.reserve(ntex);
    for (const uint8_t* raw : recs) {
        SushiTexture t;
        t.raw.assign(raw, raw + kTextureRecordSize);
        t.name = Reader::cstr(raw, 0x100);
        // texels read after all records; placeholder
        textures.push_back(std::move(t));
    }
    for (SushiTexture& t : textures) {
        size_t n = Reader::u32_at(t.raw.data(), 0x1c4);
        t.texels = rr.vec(n);
    }
    o.textures = std::move(textures);
    o.meshes = readMeshes(rr);
    o.bounds = rr.vec(0x28);
    if (v21 && (o.flags & kBlocksFlag)) o.blocks = readBlocks(rr);
    return o;
}

}  // namespace sushi
