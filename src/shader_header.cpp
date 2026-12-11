#include "shader_header.hpp"

namespace sushi {

size_t Element::onDiskSize() const {
    // Matches sushi-formats sizes(): in-file bytes of one element.
    if (kind <= 3) return 4 * (size_t(kind) + 1);
    if (kind == 10) return 8;
    if (kind == 14) return 4;
    // chimp v18 kinds: 7|10|12|16 eight-byte; everything else 4
    if (kind == 7 || kind == 12 || kind == 16) return 8;
    return 4;
}

size_t Element::inMemSize() const {
    if (kind <= 3) return 4 * (size_t(kind) + 1);
    if (kind == 10) return 8;
    if (kind == 14) return 8;  // widened to short4n
    if (kind == 7 || kind == 12 || kind == 16) return 8;
    return 4;
}

std::pair<std::string, uint32_t> Element::semantic() const {
    const char* name;
    switch (usage) {
        case 0: name = "position"; break;
        case 1: name = "blendweight"; break;
        case 2: name = "blendindices"; break;
        case 3: name = "normal"; break;
        case 5:
        case 12: name = "color"; break;
        case 6:
        case 13: return {"color", 1};
        case 7: name = "texcoord"; break;
        case 8: name = "tangent"; break;
        case 9: name = "binormal"; break;
        default: name = "other"; break;
    }
    return {name, uint32_t(usageIndex)};
}

const Element* ShaderHeader::element(const std::string& sem, uint32_t index) const {
    for (const auto& s : streams)
        for (const auto& e : s.elements)
            if (e.semantic() == std::make_pair(sem, index)) return &e;
    return nullptr;
}

ShaderHeader readShaderHeader(Reader& r) {
    r.magic(0x20, "* ATI Shader File v2 *");
    ShaderHeader h;
    size_t nmisc = r.count();
    for (size_t i = 0; i < nmisc; ++i) h.misc.emplace_back(r.pstring(), r.pstring());
    size_t nstreams = r.count();
    for (size_t i = 0; i < nstreams; ++i) {
        Stream s;
        s.name = r.pstring();
        s.usage = r.pstring();
        size_t nelem = r.count();
        for (size_t e = 0; e < nelem; ++e) {
            Element el;
            el.source = r.pstring();
            el.kind = uint32_t(r.u32());
            el.usage = uint32_t(r.u32());
            el.usageIndex = r.u8();
            s.elements.push_back(std::move(el));
        }
        s.unk30 = r.u32();
        s.unk34 = r.u32();
        h.streams.push_back(std::move(s));
    }
    size_t nmaps = r.count();
    for (size_t i = 0; i < nmaps; ++i) {
        std::string name = r.pstring();
        size_t n = r.count();
        std::vector<uint32_t> ids = r.u32s(n);
        h.streamMaps.emplace_back(std::move(name), std::move(ids));
    }
    size_t ntex = r.count();
    for (size_t i = 0; i < ntex; ++i) h.textures.emplace_back(r.pstring(), r.pstring());
    return h;
}

}  // namespace sushi
