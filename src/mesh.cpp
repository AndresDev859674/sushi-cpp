#include "mesh.hpp"

#include <cstring>

namespace sushi {

namespace {

size_t onDiskSize(uint32_t kind) {
    if (kind <= 3) return 4 * (size_t(kind) + 1);
    if (kind == 10) return 8;
    if (kind == 14) return 4;
    if (kind == 7 || kind == 12 || kind == 16) return 8;
    return 4;
}

size_t inMemSize(uint32_t kind) {
    if (kind <= 3) return 4 * (size_t(kind) + 1);
    if (kind == 10) return 8;
    if (kind == 14) return 8;
    if (kind == 7 || kind == 12 || kind == 16) return 8;
    return 4;
}

// Three signed numbers of ten bits as four of sixteen.
void widen(const uint8_t* b, uint8_t* out /*8*/) {
    uint32_t v = Reader::u32_at(b, 0);
    for (int k = 0; k < 3; ++k) {
        int32_t x = int32_t((v >> (10 * k)) & 0x3ff);
        // sign extend 10 bits
        if (x & 0x200) x |= ~0x3ff;
        if (x < -511) x = -511;
        int32_t s = x * 32767 / 511;
        int16_t si = int16_t(s);
        out[k * 2] = uint8_t(si & 0xff);
        out[k * 2 + 1] = uint8_t((uint16_t(si) >> 8) & 0xff);
    }
    out[6] = 0xff; out[7] = 0x7f;  // 32767
}

}  // namespace

Mesh readMesh(Reader& r) {
    Mesh m;
    const uint8_t* raw = r.bytes(200);
    m.raw.assign(raw, raw + 200);
    std::vector<uint8_t> rawVec = m.raw;
    const uint8_t* rp = rawVec.data();

    m.shader = Reader::cstr(rp + 4, 0x80);
    m.header = readShaderHeader(r);

    size_t nframes = Reader::count_at(rp, 0x8c);
    size_t nstreams = Reader::count_at(rp, 0x98);
    size_t nib = Reader::count_at(rp, 0xa0);
    size_t ncmd = Reader::count_at(rp, 0xa8);
    size_t nsa = Reader::count_at(rp, 0xb0);
    size_t nsm = Reader::count_at(rp, 0xb8);
    size_t nparams = Reader::count_at(rp, 0xc0);

    // frame keys hold float seconds to next shape frame
    {
        std::vector<uint32_t> rawKeys = r.u32s(nframes);
        m.frameKeys.reserve(rawKeys.size());
        for (uint32_t k : rawKeys) {
            float f;
            std::memcpy(&f, &k, 4);
            m.frameKeys.push_back(f);
        }
    }

    m.frames.reserve(nframes);
    for (size_t f = 0; f < nframes; ++f) {
        auto recs = r.records(nstreams, 0x18);
        std::vector<VertexBuffer> vbs;
        vbs.reserve(nstreams);
        for (const uint8_t* rec : recs) {
            VertexBuffer vb;
            vb.raw.assign(rec, rec + 0x18);
            vb.stride = Reader::u32_at(rec, 8);
            vb.count = uint32_t(Reader::count_at(rec, 12));
            size_t size = size_t(vb.stride) * vb.count;
            vb.data = r.vec(size);
            vbs.push_back(std::move(vb));
        }
        m.frames.push_back(std::move(vbs));
    }

    {
        auto recs = r.records(nib, 0x10);
        m.indexBuffers.reserve(nib);
        for (const uint8_t* rec : recs) {
            IndexBuffer ib;
            ib.raw.assign(rec, rec + 0x10);
            uint32_t countField = Reader::u32_at(rec, 4);
            ib.wide = countField >> 31 != 0;
            ib.indices = r.indices(countField);
            m.indexBuffers.push_back(std::move(ib));
        }
    }

    {
        auto recs = r.records(ncmd, 8);
        m.commands.reserve(ncmd);
        for (const uint8_t* rec : recs) {
            uint32_t n = Reader::u32_at(rec, 0);
            auto cmds = r.records(n, 0x10);
            std::vector<Command> list;
            list.reserve(n);
            for (const uint8_t* c : cmds) {
                Command cmd;
                cmd.op = Reader::u32_at(c, 0);
                cmd.a = Reader::u32_at(c, 4);
                cmd.b = Reader::u32_at(c, 8);
                cmd.c = Reader::u32_at(c, 12);
                list.push_back(cmd);
            }
            m.commands.push_back(std::move(list));
        }
    }

    {
        auto recs = r.records(nsa, 0x1c);
        m.streamArrays.reserve(nsa);
        for (const uint8_t* rec : recs) {
            StreamArray sa;
            sa.raw.assign(rec, rec + 0x1c);
            sa.frame = Reader::u32_at(rec, 0);
            uint32_t n = Reader::u32_at(rec, 4);
            sa.vertexBuffers = r.u32s(n);
            sa.offsets = r.u32s(n);
            sa.commands = Reader::u32_at(rec, 0x10);
            uint32_t ntail = Reader::u32_at(rec, 0x14);
            sa.tail = r.u32s(ntail);
            m.streamArrays.push_back(std::move(sa));
        }
    }

    {
        auto recs = r.records(nsm, 8);
        m.streamMaps.reserve(nsm);
        for (const uint8_t* rec : recs) {
            uint32_t n = Reader::u32_at(rec, 0);
            m.streamMaps.push_back(r.u32s(n));
        }
    }

    {
        auto recs = r.records(nparams, 0x50);
        m.params.reserve(nparams);
        bool editedStyle = (Reader::u32_at(rp, 0) & 0x800000u) != 0;
        for (const uint8_t* rec : recs) {
            MeshParam p;
            p.raw.assign(rec, rec + 0x50);
            p.name = Reader::cstr(rec, 0x48);
            size_t n = Reader::count_at(rec, 0x48);
            if (editedStyle) {
                auto erecs = r.records(n, 0x85);
                p.values.reserve(n);
                for (const uint8_t* e : erecs) {
                    Edited v = Edited::readKeys(r, e);
                    v.name = p.name;  // they are set by the parameter's name
                    p.values.push_back(std::move(v));
                }
            } else {
                auto vrecs = r.records(n, 0x10);
                p.values.reserve(n);
                for (const uint8_t* v : vrecs) {
                    float vals[4] = {Reader::f32_at(v, 0), Reader::f32_at(v, 4), Reader::f32_at(v, 8),
                                     Reader::f32_at(v, 12)};
                    p.values.push_back(Edited::fixed(p.name, vals));
                }
            }
        }
    }
    return m;
}

std::vector<Mesh> readMeshes(Reader& r) {
    size_t n = r.count();
    std::vector<Mesh> out;
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) out.push_back(readMesh(r));
    return out;
}

StreamLayout streamLayout(const ShaderHeader& h, size_t stream) {
    StreamLayout out;
    if (stream >= h.streams.size()) throw Error("missing vertex stream");
    const Stream& s = h.streams[stream];
    uint32_t offset = 0;
    for (const Element& e : s.elements) {
        auto sem = e.semantic();
        AttrInfo a;
        a.name = sem.first;
        a.index = sem.second;
        a.kind = e.kind;
        a.onDisk = uint32_t(onDiskSize(e.kind));
        a.inMem = uint32_t(inMemSize(e.kind));
        a.offset = offset;
        offset += a.inMem;
        out.elements.push_back(a);
    }
    out.stride = offset;
    return out;
}

std::vector<uint8_t> widenVertices(const ShaderHeader& h, size_t stream, uint32_t strideOnDisk,
                                   const std::vector<uint8_t>& data) {
    if (stream >= h.streams.size()) throw Error("missing vertex stream");
    const Stream& s = h.streams[stream];
    size_t size = 0;
    for (const Element& e : s.elements) size += onDiskSize(e.kind);
    if (size != strideOnDisk) throw Error("vertex stride mismatch: got " + std::to_string(strideOnDisk) + " want " + std::to_string(size));
    bool anyDec3n = false;
    for (const Element& e : s.elements)
        if (e.kind == 14) anyDec3n = true;
    if (!anyDec3n) return data;

    size_t strideOut = 0;
    for (const Element& e : s.elements) strideOut += inMemSize(e.kind);
    if (data.size() % strideOnDisk != 0) throw Error("vertex data not whole strides");
    size_t nverts = data.size() / strideOnDisk;
    std::vector<uint8_t> out;
    out.reserve(nverts * strideOut);
    for (size_t v = 0; v < nverts; ++v) {
        const uint8_t* vin = data.data() + v * strideOnDisk;
        size_t at = 0;
        for (const Element& e : s.elements) {
            size_t n = onDiskSize(e.kind);
            if (e.kind == 14) {
                uint8_t tmp[8];
                widen(vin + at, tmp);
                out.insert(out.end(), tmp, tmp + 8);
            } else {
                out.insert(out.end(), vin + at, vin + at + n);
            }
            at += n;
        }
    }
    return out;
}

}  // namespace sushi
