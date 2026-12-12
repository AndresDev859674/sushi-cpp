#include "scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sushi {

namespace {

constexpr const char* kFileMagic = "* ATI Sushi 2.0 File v19 *";
constexpr const char* kMaterialV18 = "* ATI Sushi 2.0 Material v18 *";
constexpr const char* kMaterialV21 = "* ATI Sushi 2.0 Material v21 *";
constexpr size_t kTextureRecord = 0x1ed;

std::vector<std::vector<uint8_t>> table(Reader& r, const uint8_t* raw, size_t at, size_t stride) {
    size_t n = Reader::count_at(raw, at);
    std::vector<std::vector<uint8_t>> out;
    out.reserve(n);
    auto recs = r.records(n, stride);
    for (const uint8_t* p : recs) out.emplace_back(p, p + stride);
    return out;
}

std::vector<uint32_t> list(Reader& r, const uint8_t* raw, size_t at) { return r.u32s(Reader::count_at(raw, at)); }

std::vector<Group> groupItems(Reader& r, const std::vector<const uint8_t*>& recs) {
    std::vector<Group> out;
    for (const uint8_t* raw : recs) {
        Group g;
        g.raw.assign(raw, raw + 0x14);
        size_t n = Reader::count_at(raw, 4);
        auto items = r.records(n, 0x14);
        for (const uint8_t* b : items) {
            Item5 it;
            for (int k = 0; k < 5; ++k) it.v[k] = Reader::u32_at(b, k * 4);
            g.items.push_back(it);
        }
        out.push_back(std::move(g));
    }
    return out;
}

Visibility visibility(Reader& r, const uint8_t* raw, size_t at[3]) {
    Visibility v;
    auto recs = r.records(Reader::count_at(raw, at[0]), 0x14);
    std::vector<uint32_t> list1 = list(r, raw, at[1]);
    std::vector<uint32_t> list2 = list(r, raw, at[2]);
    v.groups = groupItems(r, recs);
    v.list1 = std::move(list1);
    v.list2 = std::move(list2);
    return v;
}

// Rust count8: byte as i8, max(0).
size_t count8(uint8_t b) {
    int8_t s = int8_t(b);
    return s > 0 ? size_t(s) : 0;
}

Chunk readChunk(Reader& r) {
    Chunk c;
    const uint8_t* raw = r.bytes(0x20);
    std::vector<uint8_t> rawVec(raw, raw + 0x20);
    c.raw = rawVec;
    const uint8_t* rp = rawVec.data();

    size_t ndecls = Reader::count_at(rp, 0);
    auto declRecs = r.records(ndecls, 0x15);
    for (const uint8_t* rec : declRecs) {
        std::vector<uint8_t> recVec(rec, rec + 0x15);
        size_t n = count8(rec[4]);  // count8 treats byte as i8, max(0)
        std::vector<uint8_t> body = r.vec(n);
        c.decls.emplace_back(std::move(recVec), std::move(body));
    }

    size_t nstreams = Reader::count_at(rp, 8);
    auto streamRecs = r.records(nstreams, 0x46);
    for (const uint8_t* rec : streamRecs) {
        ChunkStream st;
        if (rec == nullptr) return c;
        st.raw.resize(0x46);
        std::memcpy(st.raw.data(), rec, 0x46);
        auto elems = table(r, rec, 0x2e, 0x18);
        st.elements = std::move(elems);
        size_t nsub = Reader::count_at(rec, 0x3a);
        auto subs = r.records(nsub, 8);
        for (const uint8_t* sub : subs) {
            size_t nvb = Reader::count_at(sub, 0);
            auto vbs = r.records(nvb, 0x18);
            std::vector<std::pair<std::vector<uint8_t>, std::vector<uint8_t>>> list;
            for (const uint8_t* vb : vbs) {
                std::vector<uint8_t> vrec(vb, vb + 0x18);
                size_t n = Reader::count_at(vb, 4);
                std::vector<uint8_t> body = r.vec(n);
                list.emplace_back(std::move(vrec), std::move(body));
            }
            st.buffers.push_back(std::move(list));
        }
        c.streams.push_back(std::move(st));
    }
    size_t nib = Reader::count_at(rp, 0x10);
    auto ibRecs = r.records(nib, 0x10);
    for (const uint8_t* rec : ibRecs) {
        std::vector<uint8_t> recVec(rec, rec + 0x10);
        uint32_t countField = Reader::u32_at(rec, 0);
        std::vector<uint32_t> vals = r.indices(countField);
        c.indices.emplace_back(std::move(recVec), std::move(vals));
    }
    size_t nmaps = Reader::count_at(rp, 0x18);
    auto mapRecs = r.records(nmaps, 6);
    for (const uint8_t* rec : mapRecs) {
        std::vector<uint8_t> recVec(rec, rec + 6);
        size_t n = count8(rec[1]);
        std::vector<uint8_t> body = r.vec(n);
        c.maps.emplace_back(std::move(recVec), std::move(body));
    }
    return c;
}

}  // namespace

Edited Edited::fixed(std::string name, float v[4]) {
    Edited e;
    e.name = std::move(name);
    e.kind = 3;
    e.values.assign(v, v + 4);
    return e;
}

Edited Edited::readKeys(Reader& r, const uint8_t* raw) {
    Edited e;
    e.raw.assign(raw, raw + 0x85);
    int32_t rawKind = int32_t(Reader::u32_at(raw, 1));
    e.kind = rawKind < 0 ? -rawKind : rawKind;
    e.name = Reader::cstr(raw + 5, 0x40);
    if (e.kind >= 5 && e.kind <= 7) {
        size_t n = Reader::count_at(raw, 0x45);
        size_t width = e.kind == 7 ? 4 : 1;
        e.values = r.f32s(n * width);
        e.gaps = r.f32s(n);
        e.duration = Reader::f32_at(raw, 0x4d);
    } else {
        e.values = {Reader::f32_at(raw, 0x45), Reader::f32_at(raw, 0x49), Reader::f32_at(raw, 0x4d),
                    Reader::f32_at(raw, 0x51)};
        if (e.kind == 1) {
            uint32_t asInt = Reader::u32_at(raw, 0x45);
            e.values[0] = float(int32_t(asInt));
        }
    }
    return e;
}

bool Edited::at(float time, float out[4]) const {
    size_t width;
    switch (kind) {
        case 0: return false;
        case 3:
        case 7: width = 4; break;
        default: width = 1; break;
    }
    auto key = [&](size_t i, float o[4]) -> bool {
        if (i * width + (width - 1) >= values.size()) return false;
        for (int j = 0; j < 4; ++j) o[j] = values[i * width + (j % width)];
        return true;
    };
    size_t last = gaps.size() > 0 ? gaps.size() - 1 : 0;
    if (last == 0 || duration <= 1e-6f) return key(0, out);
    float t = std::fmod(time, duration);
    if (t < 0.0f) t += duration;
    t += 1.1920929e-7f;  // f32::EPSILON
    size_t i = 0;
    float start = 0.0f;
    while (i + 1 < last && start + gaps[i] <= t) {
        start += gaps[i];
        ++i;
    }
    float denom = gaps[i];
    float f = denom != 0.0f ? (t - start) / denom : 0.0f;
    if (f < 0.0f) f = 0.0f;
    if (f > 1.0f) f = 1.0f;
    float a[4], b[4];
    if (!key(i, a) || !key(i + 1, b)) return false;
    if (kind == 5) {  // integers do not blend
        for (int j = 0; j < 4; ++j) out[j] = a[j];
    } else {
        for (int j = 0; j < 4; ++j) out[j] = a[j] * (1.0f - f) + b[j] * f;
    }
    return true;
}

std::vector<ChunkStream::Attribute> ChunkStream::attributes() const {
    std::vector<Attribute> out;
    uint32_t offset = 0;
    for (const auto& e : elements) {
        size_t sizePos = 12;
        uint32_t size = Reader::u32_at(e.data(), sizePos);
        uint32_t tag = Reader::u32_at(e.data(), 0);
        int sem = SemOther;
        switch (tag) {
            case 1: sem = SemPosition; break;
            case 2: sem = SemNormal; break;
            case 7: sem = SemUv; break;
            case 10: sem = SemVertexLight; break;
            case 14: sem = SemBaseColor; break;
            default: sem = SemOther; break;
        }
        out.push_back({sem, offset, size});
        offset += size;
    }
    return out;
}

uint32_t ChunkStream::stride() const { return Reader::u32_at(raw.data(), 0x42); }

int ChunkStream::indexBufferOf(size_t i) const {
    if (buffers.empty()) return -1;
    const auto& first = buffers.front();
    if (i >= first.size()) return -1;
    return int(Reader::u32_at(first[i].first.data(), 0x14));
}

long Draw::texture(size_t slot) const {
    if (slot >= 64) return -1;
    int32_t v = int32_t(Reader::u32_at(raw.data(), 4 + slot * 4));
    return v < 0 ? -1 : long(v);
}

std::vector<size_t> Draw::lights() const {
    size_t n = Reader::count_at(raw.data(), 0x104);
    if (n > 4) n = 4;
    std::vector<size_t> out;
    for (size_t i = 0; i < n; ++i) {
        int32_t v = int32_t(Reader::u32_at(raw.data(), 0x108 + i * 4));
        if (v >= 0) out.push_back(size_t(v));
    }
    return out;
}

namespace {

std::vector<Edited> edited(Reader& r, const uint8_t* raw, size_t at) {
    size_t n = Reader::count_at(raw, at);
    auto recs = r.records(n, 0x85);
    std::vector<Edited> out;
    out.reserve(n);
    for (const uint8_t* e : recs) out.push_back(Edited::readKeys(r, e));
    return out;
}

SceneFile readImpl(const std::vector<uint8_t>& data, bool globals, bool forceV18) {
    Reader rd(data);
    Reader* r = &rd;
    r->magic(0x20, kFileMagic);
    // Material version picks v18 vs v21 layouts.
    bool v18 = forceV18;
    bool v21 = false;
    // peek magic
    size_t at = r->pos();
    // read 0x20 bytes
    const uint8_t* m = r->bytes(0x20);
    std::string magic = Reader::cstr(m, 0x20);
    if (magic == kMaterialV18) {
        v18 = true;
    } else if (magic == kMaterialV21) {
        v21 = true;
    } else {
        (void)at;
        throw Error("unknown material magic \"" + magic + "\"");
    }
    (void)v21;

    const size_t cellTableStride = v18 ? 0x32c : 0x644;
    const size_t geomTableStride = v18 ? 0x32c : 0x644;
    const size_t drawTableStride = v18 ? 0x32c : 0x644;
    const size_t lightTailStride = v18 ? 0x32c : 0x644;

    SceneFile out;
    out.scene.version = v18 ? SceneVersion::V18 : SceneVersion::V21;

    const uint8_t* h = r->bytes(0x19a);
    std::vector<uint8_t> hVec(h, h + 0x19a);
    out.scene.header = hVec;
    const uint8_t* hp = hVec.data();

    if (globals) {
        if (Reader::f32_at(hp, 0x11a) > 14.0f) {
            const uint8_t* head = r->bytes(0x1c);
            size_t n = Reader::count_at(head, 4);
            auto recs = r->records(n, 0x18);
            for (const uint8_t* rec : recs) out.scene.font.emplace_back(rec, rec + 0x18);
        }
    } else {
        out.scene.materials98 = table(*r, hp, 0x9a, 0x98);
    }

    // Raw fixed tables.
    auto cellsRaw = r->records(Reader::count_at(hp, 0xa2), 0x11a);
    std::vector<std::vector<uint8_t>> cellsRawVec;
    for (const uint8_t* c : cellsRaw) cellsRawVec.emplace_back(c, c + 0x11a);

    auto groupsRaw = r->records(Reader::count_at(hp, 0xb2), 0x14);
    out.scene.listBe = list(*r, hp, 0xbe);
    out.scene.listC6 = list(*r, hp, 0xc6);

    auto geomRaw = r->records(Reader::count_at(hp, 0xce), 0x31);
    std::vector<std::vector<uint8_t>> geomRawVec;
    for (const uint8_t* g : geomRaw) geomRawVec.emplace_back(g, g + 0x31);

    auto drawsRaw = r->records(Reader::count_at(hp, 0xda), 0x12c);
    std::vector<std::vector<uint8_t>> drawsRawVec;
    for (const uint8_t* d : drawsRaw) drawsRawVec.emplace_back(d, d + 0x12c);

    auto lightsRaw = r->records(Reader::count_at(hp, 0xe2), 0x1c5);
    std::vector<std::vector<uint8_t>> lightsRawVec;
    for (const uint8_t* l : lightsRaw) lightsRawVec.emplace_back(l, l + 0x1c5);

    auto texRaw = r->records(Reader::count_at(hp, 0xea), kTextureRecord);
    std::vector<std::vector<uint8_t>> texRawVec;
    for (const uint8_t* t : texRaw) texRawVec.emplace_back(t, t + kTextureRecord);

    auto shaderRaw = r->records(Reader::count_at(hp, 0xf2), 0x90);
    std::vector<std::vector<uint8_t>> shaderRawVec;
    for (const uint8_t* s : shaderRaw) shaderRawVec.emplace_back(s, s + 0x90);

    auto mirrorsRaw = r->records(Reader::count_at(hp, 0xfa), 0x290);
    std::vector<std::vector<uint8_t>> mirrorsRawVec;
    for (const uint8_t* m : mirrorsRaw) mirrorsRawVec.emplace_back(m, m + 0x290);
    if (Reader::count_at(hp, 0x10a) != 0) throw Error("unsupported 0x310 table");

    // Remaining fixed tables come *before* per-record variable data, in table order.
    {
        auto table112 = table(*r, hp, 0x112, 0x24);
        for (auto& v : table112) out.scene.table112.push_back(std::move(v));
    }
    if (!v18) {
        // particles (v21); we read but don't render
        size_t nParticles = Reader::count_at(hp, 0x17a);
        auto partRecs = r->records(nParticles, 0x40e);
        std::vector<std::vector<uint8_t>> partRecsVec;
        for (const uint8_t* raw : partRecs) partRecsVec.emplace_back(raw, raw + 0x40e);
        for (const auto& rawVec : partRecsVec) {
            ParticleDraw p;
            p.raw = rawVec;
            p.header = readShaderHeader(*r);
            p.params = edited(*r, rawVec.data(), 0x3f2);
            out.scene.particles.push_back(std::move(p));
        }
    } else {
        // pipedream v18 shaders_17a (0x33a + header), no params
        size_t n17 = Reader::count_at(hp, 0x17a);
        auto recs17 = r->records(n17, 0x33a);
        (void)recs17;
        for (size_t k = 0; k < n17; ++k) { (void)readShaderHeader(*r); }
    }
    // textures_182
    {
        size_t nTex182 = Reader::count_at(hp, 0x182);
        auto tex182Raw = r->records(nTex182, kTextureRecord);
        std::vector<uint32_t> sizes;
        sizes.reserve(nTex182);
        for (size_t k = 0; k < nTex182; ++k) sizes.push_back(Reader::u32_at(tex182Raw[k], 0x1c4));
        for (uint32_t n : sizes) r->skip(n);   // texels for textures_182; not needed
    }
    // table_18a
    {
        size_t stride = v18 ? 0x32c : 0x644;
        auto t = table(*r, hp, 0x18a, stride);
        (void)t;
    }
    // table_192
    {
        size_t stride = v18 ? 0xd0 : 0x100;
        auto t = table(*r, hp, 0x192, stride);
        (void)t;
    }

    // Per-record variable data, in table order.
    out.scene.cells.reserve(cellsRawVec.size());
    for (const auto& raw : cellsRawVec) {
        Cell cell;
        cell.raw = raw;
        const uint8_t* rp = raw.data();
        cell.listEe = list(*r, rp, 0xee);
        cell.listFe = list(*r, rp, 0xfe);
        cell.list106 = list(*r, rp, 0x106);
        cell.table10e = table(*r, rp, 0x10e, cellTableStride);
        out.scene.cells.push_back(std::move(cell));
    }

    out.scene.groups = groupItems(*r, groupsRaw);

    out.scene.geometry.reserve(geomRawVec.size());
    for (const auto& raw : geomRawVec) {
        Geometry g;
        g.raw = raw;
        g.chunk = readChunk(*r);
        g.table25 = table(*r, raw.data(), 0x25, geomTableStride);
        out.scene.geometry.push_back(std::move(g));
    }

    out.scene.draws.reserve(drawsRawVec.size());
    for (const auto& raw : drawsRawVec) {
        Draw d;
        d.raw = raw;
        if (v18) {
            // pipedream v18: draws carry table_118 of raw 0x85 records, no trailing keys
            size_t n = Reader::count_at(raw.data(), 0x118);
            auto recs = r->records(n, 0x85);
            for (const uint8_t* e : recs) {
                // treat as fixed vec4 at +0x45? pipedream v18 table_118 raw; not needed
                (void)e;
            }
            (void)n;
        } else {
            d.params = edited(*r, raw.data(), 0x118);
        }
        // table_120
        d.table120 = table(*r, raw.data(), 0x120, drawTableStride);
        out.scene.draws.push_back(std::move(d));
    }

    out.scene.lights.reserve(lightsRawVec.size());
    for (const auto& raw : lightsRawVec) {
        Light l;
        l.raw = raw;
        const uint8_t* rp = raw.data();
        size_t table4bStride;
        if (v18) {
            table4bStride = 0x10;
        } else {
            size_t k = rp[0x19e];
            if (k > 2) k = 2;
            static const size_t kStrides[3] = {0x10, 0x5c, 0x60};
            table4bStride = kStrides[k];
        }
        l.table4b = table(*r, rp, 0x4b, table4bStride);
        {
            size_t at[3] = {0x163, 0x16f, 0x177};
            l.a = visibility(*r, rp, at);
        }
        {
            size_t at[3] = {0x17f, 0x18b, 0x193};
            l.b = visibility(*r, rp, at);
        }
        l.table1b9 = table(*r, rp, 0x1b9, lightTailStride);
        out.scene.lights.push_back(std::move(l));
    }

    // Texture texels.
    out.textures.reserve(texRawVec.size());
    for (const auto& raw : texRawVec) {
        RawTextureEntry e;
        e.raw = raw;
        size_t n = Reader::u32_at(raw.data(), 0x1c4);
        e.texels = r->vec(n);
        out.textures.push_back(std::move(e));
    }

    out.shaders.reserve(shaderRawVec.size());
    for (const auto& raw : shaderRawVec) {
        ShaderRec s;
        s.raw = raw;
        s.header = readShaderHeader(*r);
        s.table88 = table(*r, raw.data(), 0x88, 0x91);
        out.shaders.push_back(std::move(s));
    }

    out.mirrors.reserve(mirrorsRawVec.size());
    for (const auto& raw : mirrorsRawVec) {
        Mirror m;
        m.raw = raw;
        const uint8_t* rp = raw.data();
        size_t at0[3] = {0x218, 0x224, 0x22c};
        size_t at1[3] = {0x234, 0x240, 0x248};
        size_t at2[3] = {0x250, 0x25c, 0x264};
        m.sets[0] = visibility(*r, rp, at0);
        m.sets[1] = visibility(*r, rp, at1);
        m.sets[2] = visibility(*r, rp, at2);
        out.mirrors.push_back(std::move(m));
    }

    return out;
}

}  // namespace

SceneFile readScene(const std::vector<uint8_t>& data, bool globals) { return readImpl(data, globals, false); }
SceneFile readSceneFile(const std::vector<uint8_t>& data) { return readImpl(data, false, false); }
SceneFile readGlobals(const std::vector<uint8_t>& data) { return readImpl(data, true, false); }

// Rebuild count8-based decls reading. We parse decls in readChunk with count8; fix here.
}  // namespace sushi
