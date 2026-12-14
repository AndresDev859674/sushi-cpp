#include "renderer.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "common/shader_source.hpp"
#include "cube.hpp"
#include "registry/shader_name.hpp"
#include "registry/shader_registry.hpp"
#include "sds/sds_runtime.hpp"

namespace sushi {

namespace {

GLenum blendFactorToGl(shaders::BlendFactor f) {
    using shaders::BlendFactor;
    switch (f) {
        case BlendFactor::Zero: return GL_ZERO;
        case BlendFactor::One: return GL_ONE;
        case BlendFactor::SrcAlpha: return GL_SRC_ALPHA;
        case BlendFactor::InvSrcAlpha: return GL_ONE_MINUS_SRC_ALPHA;
        case BlendFactor::SrcColor: return GL_SRC_COLOR;
        case BlendFactor::InvSrcColor: return GL_ONE_MINUS_SRC_COLOR;
        case BlendFactor::DestColor: return GL_DST_COLOR;
        case BlendFactor::InvDestColor: return GL_ONE_MINUS_DST_COLOR;
        case BlendFactor::DestAlpha: return GL_DST_ALPHA;
        case BlendFactor::InvDestAlpha: return GL_ONE_MINUS_DST_ALPHA;
        default: return GL_ONE;
    }
}

using shaders::baseName;
using shaders::lower;
using shaders::trim;

// `Start(Frame, 5)` or `End(3.5)` in seconds.
float moment(const std::string& line, const std::string& what, float or_) {
    size_t i = line.find(what + "(");
    if (i == std::string::npos) return or_;
    size_t open = i + what.size() + 1;
    size_t close = line.find(')', open);
    std::string inner = close == std::string::npos ? line.substr(open) : line.substr(open, close - open);
    std::string last;
    {
        size_t comma = inner.rfind(',');
        last = comma == std::string::npos ? inner : inner.substr(comma + 1);
        size_t a = last.find_first_not_of(" \t");
        size_t z = last.find_last_not_of(" \t");
        last = a == std::string::npos ? "" : last.substr(a, z - a + 1);
    }
    try {
        float v = std::stof(last);
        if (inner.find("Frame") != std::string::npos) return (v - 1.0f) / 30.0f;
        return v;
    } catch (...) { return or_; }
}

std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == ' ' || c == '\t' || c == '(' || c == ')') { if (!cur.empty()) { out.push_back(cur); cur.clear(); } }
        else cur.push_back(c);
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

bool findExt(const std::vector<std::string>& toks, const std::string& ext, std::string& out) {
    std::string want = lower(ext);
    for (const auto& t : toks) {
        std::string l = lower(t);
        if (l.size() >= want.size() && l.compare(l.size() - want.size(), want.size(), want) == 0) { out = t; return true; }
    }
    return false;
}

size_t streamOf(const Mesh& m, size_t vb) {
    for (size_t k = 0; k < m.streamArrays.size(); ++k) {
        for (uint32_t v : m.streamArrays[k].vertexBuffers)
            if (size_t(v) == vb) return k;
    }
    return 0;
}

int findSemanticStream(const ShaderHeader& h, const std::string& sem, uint32_t index) {
    for (size_t s = 0; s < h.streams.size(); ++s)
        for (const auto& e : h.streams[s].elements)
            if (e.semantic() == std::make_pair(sem, index)) return int(s);
    return -1;
}

bool findInStream(const Stream& s, const std::string& sem, uint32_t index, size_t& offset, uint32_t& kind) {
    size_t off = 0;
    for (const auto& e : s.elements) {
        if (e.semantic() == std::make_pair(sem, index)) { offset = off; kind = e.kind; return true; }
        off += e.onDiskSize();
    }
    return false;
}

void readVec(const uint8_t* p, uint32_t kind, float* out, int n) {
    if (kind <= 3) {
        int have = int(kind) + 1;
        for (int i = 0; i < n; ++i) out[i] = i < have ? Reader::f32_at(p, size_t(i) * 4) : 0.0f;
        return;
    }
    if (kind == 10) {  // short4n
        for (int i = 0; i < n; ++i) {
            int16_t v; std::memcpy(&v, p + size_t(i) * 2, 2);
            float f = float(v) / 32767.0f;
            out[i] = f < -1.0f ? -1.0f : (f > 1.0f ? 1.0f : f);
        }
        return;
    }
    if (kind == 14) {  // dec3n packed 10-10-10 + 2, three signed components normalized
        uint32_t v; std::memcpy(&v, p, 4);
        for (int i = 0; i < n && i < 3; ++i) {
            int32_t x = int32_t((v >> (10 * i)) & 0x3ff);
            if (x & 0x200) x -= 0x400;
            if (x < -511) x = -511;
            out[i] = float(x) / 511.0f;
        }
        if (n > 3) out[3] = 1.0f;
        return;
    }
    if (kind == 4) {   // D3DCOLOR BGRA bytes -> float rgb (alpha separately when needed)
        if (n > 0) out[0] = float(p[2]) / 255.0f;
        if (n > 1) out[1] = float(p[1]) / 255.0f;
        if (n > 2) out[2] = float(p[0]) / 255.0f;
        if (n > 3) out[3] = float(p[3]) / 255.0f;
        return;
    }
    if (kind == 5) {   // ubyte4
        for (int i = 0; i < n; ++i) out[i] = float(p[i]);
        return;
    }
    for (int i = 0; i < n; ++i) out[i] = 0.0f;
}

const char* kBaseNames[] = {"tBase",    "tBaseMap", "tDiffuse",  "tBaseColor", "tColor",   "tBase1", "tTexture",
                            "tBaseTex", "tBaseMap1", "tDetailmap", "tEmissive",  "tBaseSpecShift"};

int findBaseSlot(const ShaderHeader& h) {
    // Sushi shader-header texture records are (source, name); match name.
    for (size_t slot = 0; slot < h.textures.size(); ++slot) {
        std::string n = lower(h.textures[slot].second);
        std::string shortn = n; size_t ns = shortn.rfind("::"); if (ns != std::string::npos) shortn = shortn.substr(ns + 2);
        for (const char* base : kBaseNames)
            if (n == lower(base) || shortn == lower(base)) return int(slot);
    }
    for (size_t slot = 0; slot < h.textures.size(); ++slot)
        if (lower(h.textures[slot].second).find("base") != std::string::npos) return int(slot);
    // Do not treat an arbitrary first slot as base: in several Double Cross
    // materials that slot is a normal/gloss map, which produced a green tint.
    return -1;
}

int findSlotNames(const ShaderHeader& h, const std::vector<const char*>& wantNames) {
    for (size_t slot = 0; slot < h.textures.size(); ++slot) {
        const std::string n = lower(h.textures[slot].second);
        // match against unqualified name after `::` too
        std::string shortn = n;
        size_t ns = shortn.rfind("::");
        if (ns != std::string::npos) shortn = shortn.substr(ns + 2);
        for (const char* want : wantNames) { std::string w=lower(want); if (n == w || shortn == w) return int(slot); }
    }
    for (size_t slot = 0; slot < h.textures.size(); ++slot) {
        std::string n = lower(h.textures[slot].second);
        for (const char* want : wantNames) { std::string w=lower(want); if (n.find(w) != std::string::npos) return int(slot); }
    }
    return -1;
}

int findLightmapSlot(const ShaderHeader& h) {
    // Color lightmaps only. tOpacity/tBlur/tAmb are ambient-occlusion or
    // opacity maps and must not be added as RGB light.
    return findSlotNames(h, {"tLightMap", "tLightmap", "tSecondaryLightMap", "tLightMapAnim", "tLight", "tBaseLit", "tRTLight1"});
}
int findBumpSlot(const ShaderHeader& h) {
    return findSlotNames(h, {"tBump", "tBumpMap", "tNormal", "tNormalMap", "tNormalBump", "tDetailNormals", "tNoiseBump", "tPuddleNormals", "tSecondBump"});
}

int findCubeSlot(const ShaderHeader& h) {
    return findSlotNames(h, {"tCubeEnv", "tCubeMap", "tCube", "tEnvironment", "tEnvironment2", "tReflection", "tReflCubemap1", "tReflectionCubemap",
                             "tReflCubemap", "tReflCubemap2", "tRefraction", "tRefractionCube", "tSpectral", "tSpectralCube"});
}

glm::vec3 paramVec(const std::vector<Edited>& params, const std::string& name, glm::vec3 or_, float time) {
    for (const Edited& e : params)
        if (e.name == name) {
            float v[4];
            if (e.at(time, v)) return glm::vec3(v[0], v[1], v[2]);
            if (e.values.size() >= 3) return glm::vec3(e.values[0], e.values[1], e.values[2]);
        }
    return or_;
}

float paramFloat(const std::vector<Edited>& params, const std::string& name, float or_, float time) {
    for (const Edited& e : params)
        if (e.name == name) { float v[4]; if (e.at(time, v)) return v[0]; if (!e.values.empty()) return e.values[0]; }
    return or_;
}

// --- per-mesh / per-draw `Edited` shader parameters ---

bool evalEdited(const Edited& e, float time, float v[4]) {
    if (e.at(time, v)) return true;
    if (e.values.size() >= 4) { v[0]=e.values[0]; v[1]=e.values[1]; v[2]=e.values[2]; v[3]=e.values[3]; return true; }
    if (!e.values.empty()) { v[0]=e.values[0]; v[1]=v[2]=v[3]=v[0]; return true; }
    return false;
}

float meshEditedFloat(const Mesh& m, const std::vector<Edited>& overrides, const std::vector<std::string>& names, float or_, float time) {
    for (const std::string& name : names) {
        for (const Edited& e : overrides)
            if (e.name == name) { float v[4]; if (evalEdited(e, time, v)) return v[0]; }
        for (const MeshParam& p : m.params)
            if (p.name == name && !p.values.empty()) { float v[4]; if (evalEdited(p.values[0], time, v)) return v[0]; }
    }
    return or_;
}

glm::vec3 meshEditedVec(const Mesh& m, const std::vector<Edited>& overrides, const std::vector<std::string>& names, glm::vec3 or_, float time) {
    for (const std::string& name : names) {
        for (const Edited& e : overrides)
            if (e.name == name) { float v[4]; if (evalEdited(e, time, v)) return glm::vec3(v[0], v[1], v[2]); }
        for (const MeshParam& p : m.params)
            if (p.name == name && !p.values.empty()) { float v[4]; if (evalEdited(p.values[0], time, v)) return glm::vec3(v[0], v[1], v[2]); }
    }
    return or_;
}

glm::vec4 meshEditedVec4(const Mesh& m, const std::vector<Edited>& overrides, const std::vector<std::string>& names, glm::vec4 or_, float time) {
    for (const std::string& name : names) {
        for (const Edited& e : overrides)
            if (e.name == name) { float v[4]; if (evalEdited(e, time, v)) return glm::vec4(v[0], v[1], v[2], v[3]); }
        for (const MeshParam& p : m.params)
            if (p.name == name && !p.values.empty()) { float v[4]; if (evalEdited(p.values[0], time, v)) return glm::vec4(v[0], v[1], v[2], v[3]); }
    }
    return or_;
}

struct SceneLightInfo {
    glm::vec3 position{0.0f};
    glm::vec3 direction{0.0f, 0.0f, -1.0f};
    glm::vec3 color{1.0f};
    float intensity = 1.0f;
    bool spot = false;
    bool limited = false;   // range matters (+0x24)
    bool diffuse = true;    // +0x19b
    bool specular = true;   // +0x19c
    float range = 1000.0f;
    float cone = 90.0f;    // full cone angle, degrees
    float inner = 45.0f;   // inner cone angle, degrees
    float extra = 0.0f;    // number beside the first axis (+0x7b)
    bool always = false;
    bool objectAmbient = false;
};

SceneLightInfo lightAt(const Light& l) {
    SceneLightInfo info;
    const uint8_t* r = l.raw.data();
    if (l.raw.size() < 0x1c5) return info;
    auto f32 = [&](size_t o) { return Reader::f32_at(r, o); };
    auto v3 = [&](size_t o) { return glm::vec3(f32(o), f32(o + 4), f32(o + 8)); };
    info.position = v3(0x5f);
    info.direction = v3(0x8f);
    if (glm::length(info.direction) > 1e-6f) info.direction = glm::normalize(info.direction);
    else info.direction = glm::vec3(0, 0, -1);
    info.color = v3(0x36);
    info.intensity = f32(0x2e);
    info.spot = Reader::u32_at(r, 0x20) == 1;
    info.limited = Reader::u32_at(r, 0x24) != 0;
    info.diffuse = r[0x19b] != 0;
    info.specular = r[0x19c] != 0;
    info.range = f32(0x32);
    info.cone = f32(0x53);
    info.inner = f32(0x5b);
    info.extra = f32(0x7b);
    info.always = r[0x19d] == 1;
    info.objectAmbient = r[0x2a] == 1;
    return info;
}

// Light::reach from the original engine: how strongly a sphere is lit.
float lightReach(const SceneLightInfo& l, const glm::vec3& center, float radius) {
    if (glm::length(l.color) * l.intensity < 1e-6f) return 0.0f;
    const glm::vec3 to = center - l.position;
    const float distance = glm::length(to);
    const float left = distance - radius;
    float strength = 1.0f;
    if (l.spot) {
        if (left < 0.0f) return 1.0f;
        const float angle = glm::degrees(std::acos(glm::clamp(glm::dot(to / std::max(distance, 1e-6f), l.direction), -1.0f, 1.0f)));
        const float half = l.cone * 0.5f;
        const float spread = glm::degrees(std::asin(glm::clamp(radius / std::max(left, 1e-6f), 0.0f, 1.0f)));
        if (half + spread < angle) return 0.0f;
        strength = 1.0f - glm::clamp((angle - spread) / std::max(half, 1e-6f), 0.0f, 1.0f);
    }
    if (l.limited && left >= l.range) return 0.0f;
    return strength;
}

}  // namespace


// ---------------- command scan ----------------

std::vector<SubDraw> scanMeshDraws(const Mesh& m, size_t streamArrayIdx) {
    std::vector<SubDraw> out;
    if (m.streamArrays.empty()) {
        if (!m.indexBuffers.empty() && !m.frames.empty() && !m.frames[0].empty() && !m.frames[0][0].data.empty()) {
            SubDraw d;
            d.count = uint32_t(m.indexBuffers[0].indices.size());
            if (d.count == 0) return out;
            for (int k = 0; k < 100; ++k) d.slots[k] = k;
            d.any = true;
            out.push_back(d);
        }
        return out;
    }
    size_t saIdx = streamArrayIdx;
    if (saIdx >= m.streamArrays.size()) saIdx = 0;
    // map slot 0 picks which stream array; keep caller value.
    const StreamArray& sa = m.streamArrays[saIdx];
    size_t mapIndex = 0;
    for (size_t mi = 0; mi < m.streamMaps.size(); ++mi) {
        for (uint32_t sid : m.streamMaps[mi]) if (sid == saIdx) { mapIndex = mi; break; }
    }
    if (m.commands.empty()) return out;
    size_t cmdList = sa.commands < m.commands.size() ? sa.commands : 0;
    const auto& cmds = m.commands[cmdList];
    int baseSlot = findBaseSlot(m.header);
    int lightSlot = findLightmapSlot(m.header);
    int bumpSlot = findBumpSlot(m.header);
    int cubeSlot = findCubeSlot(m.header);
    int glossSlot = findSlotNames(m.header, {"tSpec", "tSpecular", "tGloss"});
    int puddleSlot = findSlotNames(m.header, {"tPuddleMap", "tPuddleMask"});
    int slots[100];
    for (int k = 0; k < 100; ++k) slots[k] = k;   // identity default; op1 overrides
    std::vector<Edited> selectedParams;
    int texBound[64];
    for (int k = 0; k < 64; ++k) texBound[k] = -1;
    int vbSlot = 0, ibSlot = 0, vbGlobal = 0;
    bool haveStreams = false;

    for (const Command& c : cmds) {
        uint32_t a = c.a, b = c.b;
        switch (c.op) {
            case 0:
                if (haveStreams && b >= a) {
                    SubDraw d;
                    d.start = a;
                    d.count = b - a + 1;
                    for (int k = 0; k < 100; ++k) d.slots[k] = slots[k];
                    d.vbSlot = vbSlot;
                    d.ibSlot = ibSlot;
                    d.vbGlobal = vbGlobal;
                    d.mapIndex = mapIndex;
                    d.any = true;
                    if (baseSlot >= 0 && baseSlot < 64) d.baseTexIndex = texBound[baseSlot];
                    if (lightSlot >= 0 && lightSlot < 64) d.lightTexIndex = texBound[lightSlot];
                    if (bumpSlot >= 0 && bumpSlot < 64) d.bumpTexIndex = texBound[bumpSlot];
                    if (cubeSlot >= 0 && cubeSlot < 64) d.cubeTexIndex = texBound[cubeSlot];
                    if (glossSlot >= 0 && glossSlot < 64) d.glossTexIndex = texBound[glossSlot];
                    if (puddleSlot >= 0 && puddleSlot < 64) d.puddleTexIndex = texBound[puddleSlot];
                    d.params = selectedParams;
                    out.push_back(d);
                }
                break;
            case 1: if (a < 100) slots[a] = int(b); break;
            case 2: if (a < 64) texBound[a] = int(b); break;
            case 3:   // per-draw `Edited` param value selection
                if (a < m.params.size() && b < m.params[a].values.size()) {
                    Edited e = m.params[a].values[b];
                    e.name = m.params[a].name;   // meshes set them by parameter name
                    bool replaced = false;
                    for (auto& s : selectedParams) if (s.name == e.name) { s = e; replaced = true; break; }
                    if (!replaced) selectedParams.push_back(std::move(e));
                }
                break;
            case 4:
                vbSlot = int(a);
                if (!sa.offsets.empty()) { size_t x = a < sa.offsets.size() ? a : 0; ibSlot = int(sa.offsets[x]); }
                if (!sa.vertexBuffers.empty()) { size_t x = a < sa.vertexBuffers.size() ? a : 0; vbGlobal = int(sa.vertexBuffers[x]); }
                haveStreams = true;
                break;
            default: break;
        }
    }
    if (out.empty() && !m.indexBuffers.empty()) {
        SubDraw d;
        d.count = uint32_t(m.indexBuffers[0].indices.size());
        if (d.count > 0) {
            for (int k = 0; k < 100; ++k) d.slots[k] = k;
            if (!m.frames.empty() && !m.frames[0].empty()) d.vbGlobal = 0;
            d.any = true;
            out.push_back(d);
        }
    }
    return out;
}

// ---------------- canonical conversion ----------------

namespace {

struct StreamSrc { size_t off = 0; uint32_t kind = 0; bool present = false; };

StreamSrc locate(const ShaderHeader& h, size_t streamIdx, const std::string& sem, uint32_t index) {
    StreamSrc r;
    if (streamIdx >= h.streams.size()) return r;
    if (findInStream(h.streams[streamIdx], sem, index, r.off, r.kind)) r.present = true;
    return r;
}

// Pick the UV set named by `want` (e.g. UV(Base)); fall back to first texcoord.
StreamSrc locateUv(const ShaderHeader& h, size_t streamIdx, const std::string& wantName) {
    StreamSrc r;
    if (streamIdx >= h.streams.size()) return r;
    const Stream& s = h.streams[streamIdx];
    size_t off = 0;
    bool anyUv = false; size_t anyOff = 0; uint32_t anyKind = 0;
    const std::string want = lower(wantName);
    // "UV(Opacity)" -> "opacity"; accept either the full form or the token.
    std::string token = want;
    size_t lp = token.find('(');
    if (lp != std::string::npos) {
        token = token.substr(lp + 1);
        if (!token.empty() && token.back() == ')') token.pop_back();
    }
    auto scan = [&](bool exact, bool contains, const std::string& needle) -> bool {
        off = 0;
        for (const Element& e : s.elements) {
            size_t cur = off; off += e.onDiskSize();
            if (e.semantic().first != "texcoord") continue;
            if (!anyUv) { anyUv = true; anyOff = cur; anyKind = e.kind; }
            const std::string src = lower(e.source);
            if (exact && (src == want || src == token)) { r.off = cur; r.kind = e.kind; r.present = true; return true; }
            if (contains && src.find(needle) != std::string::npos) { r.off = cur; r.kind = e.kind; r.present = true; return true; }
        }
        return false;
    };
    if (scan(true, false, "")) return r;
    if (scan(false, true, token)) return r;
    if (token != "base" && scan(false, true, "base")) return r;
    if (anyUv) { r.off = anyOff; r.kind = anyKind; r.present = true; return r; }
    return r;
}

}  // namespace

bool meshStreamToCanonical(const Mesh& m, size_t vbGlobal, std::vector<gl::CanonicalVertex>& verts, size_t frame) {
    if (m.frames.empty() || frame >= m.frames.size() || vbGlobal >= m.frames[frame].size()) return false;
    const VertexBuffer& vb = m.frames[frame][vbGlobal];
    if (vb.count == 0 || vb.data.empty()) return false;

    // single-stream Sushi meshes; find stream containing POSITION
    size_t streamIdx = streamOf(m, vbGlobal);
    if (streamIdx >= m.header.streams.size()) streamIdx = 0;
    // which shader stream? Sushi stream_arrays[k] maps which shader stream k fills; stream arrays list per-set vbs.
    // For single-stream meshes streamIdx=0. Fall back to scanning streams for POSITION.
    if (findSemanticStream(m.header, "position", 0) >= 0 && m.header.streams.size() == 1) streamIdx = 0;

    size_t strideOnDisk = vb.stride;
    const uint8_t* data = vb.data.data();

    StreamSrc pos = locate(m.header, streamIdx, "position", 0);
    if (!pos.present) { int s = findSemanticStream(m.header, "position", 0); if (s >= 0) { streamIdx = size_t(s); pos = locate(m.header, streamIdx, "position", 0); } }
    if (!pos.present) return false;
    StreamSrc normal = locate(m.header, streamIdx, "normal", 0);
    StreamSrc uv = locateUv(m.header, streamIdx, "UV(Base)");
    StreamSrc uv1 = locateUv(m.header, streamIdx, "UV(Opacity)");
    StreamSrc w = locate(m.header, streamIdx, "blendweight", 0);
    StreamSrc idx = locate(m.header, streamIdx, "blendindices", 0);
    StreamSrc color = locate(m.header, streamIdx, "color", 0);
    if (!color.present) color = locate(m.header, streamIdx, "color", 1);
    StreamSrc tangent = locate(m.header, streamIdx, "tangent", 0);
    StreamSrc binormal = locate(m.header, streamIdx, "binormal", 0);

    size_t expect = 0;
    for (const auto& e : m.header.streams[streamIdx].elements) expect += e.onDiskSize();
    if (expect != strideOnDisk) return false;

    size_t n = vb.count;
    verts.resize(n);
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* v = data + i * strideOnDisk;
        gl::CanonicalVertex& o = verts[i];
        std::memset(&o, 0, sizeof o);
        readVec(v + pos.off, pos.kind, o.pos, 3);
        if (normal.present) readVec(v + normal.off, normal.kind, o.normal, 3);
        if (uv.present) readVec(v + uv.off, uv.kind, o.uv, 2);
        if (uv1.present) readVec(v + uv1.off, uv1.kind, o.uv1, 2);
        else { o.uv1[0] = o.uv[0]; o.uv1[1] = o.uv[1]; }
        o.w[0] = 1.0f; o.w[1] = o.w[2] = o.w[3] = 0.0f;
        o.idx[0] = o.idx[1] = o.idx[2] = o.idx[3] = 0.0f;
        o.color[0] = o.color[1] = o.color[2] = o.color[3] = 1.0f;
        if (w.present && w.kind <= 3) readVec(v + w.off, w.kind, o.w, 4);
        if (idx.present && (idx.kind == 5 || idx.kind == 4)) {
            o.idx[0] = float(v[idx.off + 0]);
            o.idx[1] = float(v[idx.off + 1]);
            o.idx[2] = float(v[idx.off + 2]);
            o.idx[3] = float(v[idx.off + 3]);
        }
        if (color.present) {
            if (color.kind == 4) {
                o.color[0] = float(v[color.off + 2]) / 255.0f;
                o.color[1] = float(v[color.off + 1]) / 255.0f;
                o.color[2] = float(v[color.off + 0]) / 255.0f;
                o.color[3] = float(v[color.off + 3]) / 255.0f;
            } else if (color.kind == 5) {
                o.color[0] = float(v[color.off + 0]) / 255.0f;
                o.color[1] = float(v[color.off + 1]) / 255.0f;
                o.color[2] = float(v[color.off + 2]) / 255.0f;
                o.color[3] = float(v[color.off + 3]) / 255.0f;
            } else readVec(v + color.off, color.kind, o.color, 4);
        }
        if (tangent.present) readVec(v + tangent.off, tangent.kind, o.tangent, 3);
        if (binormal.present) readVec(v + binormal.off, binormal.kind, o.binormal, 3);
    }
    return true;
}



bool meshStreamToCanonicalFrame(const Mesh& m, size_t vbGlobal, int frame, std::vector<gl::CanonicalVertex>& verts) {
    if (frame < 0) frame = 0;
    size_t f = size_t(frame);
    if (m.frames.empty() || f >= m.frames.size()) f = 0;
    if (vbGlobal >= m.frames[f].size() || m.frames[f][vbGlobal].count == 0) {
        // What stays the same is stored in the first frame only (original behavior).
        if (m.frames.empty() || vbGlobal >= m.frames[0].size()) return false;
        f = 0;
    }
    return meshStreamToCanonical(m, vbGlobal, verts, f);
}

namespace {

// Maps a stream-array index to the shader stream whose layout it uses
// (same rule as the original engine's stream_numbers).
std::vector<size_t> streamNumberMap(const Mesh& m) {
    std::vector<size_t> out;
    const bool same = m.header.streams.size() == m.streamArrays.size();
    size_t next = 0;
    for (size_t k = 0; k < m.streamArrays.size(); ++k) {
        if (same) { out.push_back(k); continue; }
        const int frame = int(m.streamArrays[k].frame);
        if (k > 0 && frame <= 0) ++next;
        out.push_back(m.header.streams.empty() ? 0 : std::min(next, m.header.streams.size() - 1));
    }
    return out;
}

// Assemble one vertex from every stream in a stream map. Sushi meshes may
// split position, normals, weights, indices and UVs across streams.
bool meshStreamToCanonicalMap(const Mesh& m, size_t mapIndex, size_t vbSlot, int frame,
                              std::vector<gl::CanonicalVertex>& verts) {
    if (m.streamMaps.empty() || m.frames.empty()) return false;
    if (mapIndex >= m.streamMaps.size()) mapIndex = 0;
    size_t f = frame < 0 ? 0 : size_t(frame);
    if (f >= m.frames.size()) f = 0;
    const std::vector<size_t> streamNumbers = streamNumberMap(m);

    struct Source { const VertexBuffer* vb; size_t headerStream; };
    std::vector<Source> sources;
    size_t count = 0;
    for (uint32_t k : m.streamMaps[mapIndex]) {
        if (k >= m.streamArrays.size()) continue;
        if (vbSlot >= m.streamArrays[k].vertexBuffers.size()) continue;
        const uint32_t vbIndex = m.streamArrays[k].vertexBuffers[vbSlot];
        const VertexBuffer* vb = nullptr;
        if (vbIndex < m.frames[f].size() && m.frames[f][vbIndex].count > 0) vb = &m.frames[f][vbIndex];
        else if (vbIndex < m.frames[0].size() && m.frames[0][vbIndex].count > 0) vb = &m.frames[0][vbIndex];
        if (!vb || vb->data.empty()) continue;
        const size_t hs = k < streamNumbers.size() ? streamNumbers[k] : 0;
        if (hs >= m.header.streams.size()) continue;
        size_t expect = 0;
        for (const Element& e : m.header.streams[hs].elements) expect += e.onDiskSize();
        if (expect != vb->stride) continue;
        if (count == 0 || vb->count < count) count = vb->count;
        sources.push_back({vb, hs});
    }
    if (sources.empty() || count == 0) return false;

    verts.resize(count);
    for (size_t i = 0; i < count; ++i) {
        gl::CanonicalVertex& o = verts[i];
        std::memset(&o, 0, sizeof o);
        o.w[0] = 1.0f;
        o.color[0] = o.color[1] = o.color[2] = o.color[3] = 1.0f;
        bool haveUv = false, haveUv1 = false;
        for (const Source& src : sources) {
            const uint8_t* v = src.vb->data.data() + i * src.vb->stride;
            size_t off = 0;
            for (const Element& e : m.header.streams[src.headerStream].elements) {
                const uint8_t* p = v + off;
                off += e.onDiskSize();
                const auto sem = e.semantic();
                if (sem.second != 0) continue;   // canonical attributes are index 0
                const std::string& name = sem.first;
                if (name == "position") readVec(p, e.kind, o.pos, 3);
                else if (name == "normal") readVec(p, e.kind, o.normal, 3);
                else if (name == "tangent") readVec(p, e.kind, o.tangent, 3);
                else if (name == "binormal") readVec(p, e.kind, o.binormal, 3);
                else if (name == "blendweight") readVec(p, e.kind, o.w, 4);
                else if (name == "blendindices") {
                    if (e.kind == 5 || e.kind == 4) { for (int n = 0; n < 4; ++n) o.idx[n] = float(p[n]); }
                    else readVec(p, e.kind, o.idx, 4);
                } else if (name == "color") {
                    if (e.kind == 4) {
                        o.color[0] = float(p[2]) / 255.0f; o.color[1] = float(p[1]) / 255.0f;
                        o.color[2] = float(p[0]) / 255.0f; o.color[3] = float(p[3]) / 255.0f;
                    } else if (e.kind == 5) {
                        for (int n = 0; n < 4; ++n) o.color[n] = float(p[n]) / 255.0f;
                    } else readVec(p, e.kind, o.color, 4);
                } else if (name == "texcoord") {
                    const std::string source = lower(e.source);
                    const bool isLight = source.find("opacity") != std::string::npos || source.find("light") != std::string::npos;
                    if (isLight && !haveUv1) { readVec(p, e.kind, o.uv1, 2); haveUv1 = true; }
                    else if (!haveUv) { readVec(p, e.kind, o.uv, 2); haveUv = true; }
                    else if (!haveUv1) { readVec(p, e.kind, o.uv1, 2); haveUv1 = true; }
                }
            }
        }
        if (!haveUv1) { o.uv1[0] = o.uv[0]; o.uv1[1] = o.uv[1]; }
    }
    return true;
}

}  // namespace

bool sceneChunkStreamToCanonical(const Chunk& chunk, size_t streamIdx, size_t vbInStream, size_t ibSlot,
                                 std::vector<gl::CanonicalVertex>& verts, std::vector<uint32_t>& indicesOut) {
    if (streamIdx >= chunk.streams.size()) return false;
    const ChunkStream& st = chunk.streams[streamIdx];
    if (st.buffers.empty()) return false;
    // which map slot holds this vb? scene renders map slot 0; we read lists per map slot.
    const auto& list = st.buffers.front();
    if (vbInStream >= list.size()) return false;
    const std::vector<uint8_t>& data = list[vbInStream].second;
    uint32_t stride = st.stride();
    if (stride == 0) return false;

    int posOff = -1, normalOff = -1, uvOff = -1, vlightOff = -1, baseColorOff = -1;
    size_t scan = 0;
    for (const auto& e : st.elements) {
        uint32_t tag = Reader::u32_at(e.data(), 0);
        uint32_t size = Reader::u32_at(e.data(), 12);
        if (tag == 1 && posOff < 0) posOff = int(scan);
        if (tag == 2 && normalOff < 0) normalOff = int(scan);
        if (tag == 7 && uvOff < 0) uvOff = int(scan);   // first Uv; prefer Uv(Base) in practice
        if (tag == 10 && vlightOff < 0) vlightOff = int(scan);
        if (tag == 14 && baseColorOff < 0) baseColorOff = int(scan);
        scan += size;
    }
    if (posOff < 0) return false;
    size_t n = data.size() / stride;
    verts.resize(n);
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* v = data.data() + i * stride;
        gl::CanonicalVertex& o = verts[i];
        std::memset(&o, 0, sizeof o);
        o.pos[0] = Reader::f32_at(v, size_t(posOff));
        o.pos[1] = Reader::f32_at(v, size_t(posOff) + 4);
        o.pos[2] = Reader::f32_at(v, size_t(posOff) + 8);
        if (normalOff >= 0) {
            o.normal[0] = Reader::f32_at(v, size_t(normalOff));
            o.normal[1] = Reader::f32_at(v, size_t(normalOff) + 4);
            o.normal[2] = Reader::f32_at(v, size_t(normalOff) + 8);
        }
        if (uvOff >= 0) { o.uv[0] = Reader::f32_at(v, size_t(uvOff)); o.uv[1] = Reader::f32_at(v, size_t(uvOff) + 4); }
        // Scene chunk stream elements do not expose the UV source names here,
        // so the secondary UV falls back to the first until it is identified.
        o.uv1[0] = o.uv[0]; o.uv1[1] = o.uv[1];
        o.w[0] = 1.0f; o.idx[0] = o.idx[1] = o.idx[2] = o.idx[3] = 0.0f;
        o.color[0] = o.color[1] = o.color[2] = o.color[3] = 1.0f;
        int colOff = baseColorOff >= 0 ? baseColorOff : vlightOff;
        if (colOff >= 0) {
            o.color[0] = float(v[colOff + 2]) / 255.0f;
            o.color[1] = float(v[colOff + 1]) / 255.0f;
            o.color[2] = float(v[colOff + 0]) / 255.0f;
            o.color[3] = float(v[colOff + 3]) / 255.0f;
        }
    }
    if (ibSlot < chunk.indices.size()) indicesOut = chunk.indices[ibSlot].second;
    return true;
}

// ---------------- engine ----------------

SushiEngine::SushiEngine() = default;
SushiEngine::~SushiEngine() { shutdown(); }

size_t SushiEngine::meshCount() const {
    size_t n = sceneMeshCache_.size();
    for (const auto& m : models_) n += m->meshes.size();
    return n;
}

bool SushiEngine::init(int maxBones_) {
    maxBones = maxBones_;
    int maxComponents = 16384;
    glGetIntegerv(0x8B4C /*GL_MAX_VERTEX_UNIFORM_COMPONENTS*/, &maxComponents);
    if (maxComponents > 0) {
        int availBones = (maxComponents - 128) / 16;
        if (availBones < maxBones) maxBones = std::max(8, availBones);
    }
    if (maxBones > 100) maxBones = 100;
    if (maxBones < 1) maxBones = 1;

    if (!sceneProgram_.build(shaders::sceneVertex(maxBones), shaders::sceneFragment(), "sushi-scene")) return false;
    if (!particleProgram_.build(shaders::particleVertex(), shaders::particleFragment(), "sushi-particles")) return false;
    if (!splashProgram_.build(shaders::splashParticleVertex(), shaders::splashParticleFragment(), "sushi-splash-particles")) return false;
    if (!dropletsProgram_.build(shaders::dropletParticleVertex(), shaders::dropletParticleFragment(), "sushi-droplet-particles")) return false;
    if (!shadowProgram_.build(shaders::shadowVertex(maxBones), shaders::shadowFragment(), "sushi-shadow")) return false;
    if (!presentProgram_.build(shaders::presentVertex(), shaders::presentFragment(), "sushi-present")) return false;
    if (!bloomBrightProgram_.build(shaders::presentVertex(), shaders::bloomBrightFragment(), "sushi-bloom-bright")) return false;
    if (!bloomBlurProgram_.build(shaders::presentVertex(), shaders::bloomBlurFragment(), "sushi-bloom-blur")) return false;
    if (!bloomCompositeProgram_.build(shaders::presentVertex(), shaders::bloomCompositeFragment(), "sushi-bloom-composite")) return false;
    if (!brightnessProgram_.build(shaders::presentVertex(), shaders::brightnessRescaleFragment(), "sushi-brightness-rescale")) return false;
    if (!copyProgram_.build(shaders::presentVertex(), shaders::copyFragment(), "sushi-copy")) return false;
    if (!overlayProgram_.build(shaders::overlayVertex(), shaders::overlayFragment(), "sushi-overlay")) return false;

    {  // blank white
        uint8_t white[4] = {255, 255, 255, 255};
        auto t = std::make_unique<gl::Texture>();
        t->uploadRgba8(1, 1, white);
        blankTexture_ = t->id();
        ownedTextures_.push_back(std::move(t));
    }
    {  // checkerboard
        const int n = 8;
        std::vector<uint8_t> px(size_t(n) * n * 4);
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                bool c = ((x + y) & 1) != 0;
                size_t o = (size_t(y) * n + x) * 4;
                px[o] = c ? 255 : 64; px[o + 1] = c ? 32 : 200; px[o + 2] = c ? 200 : 32; px[o + 3] = 255;
            }
        auto t = std::make_unique<gl::Texture>();
        t->uploadRgba8(n, n, px.data());
        checkerTexture_ = t->id();
        ownedTextures_.push_back(std::move(t));
    }
    {  // blank white cube map
        auto t = std::make_unique<gl::Texture>();
        std::vector<uint8_t> white(4, 255);
        std::vector<std::vector<uint8_t>> faces(6, white);
        t->uploadCubeLevels(1, 1, faces);
        blankCubeTexture_ = t->id();
        cubeTextureIds_.insert(blankCubeTexture_);
        ownedTextures_.push_back(std::move(t));
    }
    ensureQuad();
    return true;
}

void SushiEngine::shutdown() {
    sceneProgram_ = gl::Program();
    particleProgram_ = gl::Program();
    splashProgram_ = gl::Program();
    dropletsProgram_ = gl::Program();
    shadowProgram_ = gl::Program();
    presentProgram_ = gl::Program();
    bloomBrightProgram_ = gl::Program();
    bloomBlurProgram_ = gl::Program();
    bloomCompositeProgram_ = gl::Program();
    brightnessProgram_ = gl::Program();
    copyProgram_ = gl::Program();
    overlayProgram_ = gl::Program();
    sceneMeshCache_.clear();
    objMeshCache_.clear();
    morphScratch_.clear();
    ownedTextures_.clear();
    models_.clear();
    instances_.clear();
    particleSets_.clear();
    if (quadVbo_ && gl::pfnDeleteBuffers) { gl::pfnDeleteBuffers(1, &quadVbo_); quadVbo_ = 0; }
    sceneFbo_.reset();
    bloomFboA_.reset();
    bloomFboB_.reset();
    reflectionFbo_.reset();
    shadowFbo_.reset();
    postFbo_.reset();
}

void SushiEngine::ensureQuad() {
    if (quadVbo_ || !gl::pfnGenBuffers) return;
    float verts[24] = {-1, -1, 0, 0,  1, -1, 1, 0,  1, 1, 1, 1,  -1, -1, 0, 0,  1, 1, 1, 1,  -1, 1, 0, 1};
    gl::pfnGenBuffers(1, &quadVbo_);
    gl::pfnBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    gl::pfnBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    gl::pfnBindBuffer(GL_ARRAY_BUFFER, 0);
}

void SushiEngine::renderFullscreen(GLuint texture, gl::Program& prog, const std::string& samplerName,
                                   GLuint texture2, const std::string& samplerName2) {
    prog.use();
    if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    prog.set1i(samplerName, 0);
    if (texture2) {
        if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, texture2);
        prog.set1i(samplerName2, 1);
        if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
    }
    gl::pfnBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    gl::pfnVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    gl::pfnEnableVertexAttribArray(0);
    gl::pfnVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(8));
    gl::pfnEnableVertexAttribArray(1);
    for (int i = 2; i < 10; ++i) gl::pfnDisableVertexAttribArray(i);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    gl::pfnDisableVertexAttribArray(0);
    gl::pfnDisableVertexAttribArray(1);
    gl::pfnBindBuffer(GL_ARRAY_BUFFER, 0);
}

void SushiEngine::ensureFbo(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (fboW_ == w && fboH_ == h && sceneFbo_ && sceneFbo_->valid()) return;
    fboW_ = w; fboH_ = h;
    sceneFbo_ = std::make_unique<gl::Fbo>();
    sceneFbo_->create(uint32_t(w), uint32_t(h));
    postFbo_ = std::make_unique<gl::Fbo>();
    postFbo_->create(uint32_t(w), uint32_t(h));
    int bw = std::max(1, w / 4), bh = std::max(1, h / 4);
    bloomFboA_ = std::make_unique<gl::Fbo>();
    bloomFboA_->create(uint32_t(bw), uint32_t(bh));
    bloomFboB_ = std::make_unique<gl::Fbo>();
    bloomFboB_->create(uint32_t(bw), uint32_t(bh));
    if (!reflectionFbo_) {
        reflectionFbo_ = std::make_unique<gl::Fbo>();
        reflectionFbo_->create(512, 384);   // original `cReflection` 512x384
    }
    if (!shadowFbo_) {
        shadowFbo_ = std::make_unique<gl::Fbo>();
        shadowFbo_->createShadow(uint32_t(shadowSize_), uint32_t(shadowSize_));
        glBindTexture(GL_TEXTURE_2D, shadowFbo_->colorTexture());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
}

// ---------------- textures ----------------

std::string textureKey(const std::string& name) { return lower(baseName(name)); }

void SushiEngine::registerTexture(const SushiTexture& t, GLuint id) {
    if (!id || t.name.empty()) return;
    std::string key = textureKey(t.name);
    if (!key.empty() && byName_.find(key) == byName_.end()) byName_[key] = id;
}

GLuint SushiEngine::findNamedTexture(const std::string& name) {
    auto it = byName_.find(textureKey(name));
    return it == byName_.end() ? 0 : it->second;
}

namespace {
bool s3tcAvailable() {
    return gl::hasExtension("GL_EXT_texture_compression_s3tc") || gl::hasExtension("GL_S3_s3tc") ||
           gl::hasExtension("GL_ARB_texture_compression_s3tc");
}
}  // namespace

GLuint SushiEngine::uploadSushiTexture(const SushiTexture& t) {
    if (t.texels.empty()) return findNamedTexture(t.name);
    TexFormat fmt = t.format();
    if (fmt == TexFormat::Unknown) return findNamedTexture(t.name);

    GLuint existing = findNamedTexture(t.name);
    if (existing) return existing;

    uint32_t w = t.width(), h = t.height();
    if (w == 0 || h == 0) return findNamedTexture(t.name);

    auto glTex = std::make_unique<gl::Texture>();
    bool cube = t.isCube();
    uint32_t faces = cube ? 6 : 1;

    bool wantCompressed = s3tcAvailable() && !cube && (w % 4 == 0) && (h % 4 == 0) &&
                          (fmt == TexFormat::Dxt1 || fmt == TexFormat::Dxt5);
    if (wantCompressed) {
        size_t bs = fmt == TexFormat::Dxt1 ? 8 : 16;
        GLenum internal = fmt == TexFormat::Dxt1 ? 0x83F1 : 0x83F3;
        std::vector<std::vector<uint8_t>> levels;
        size_t perFace = t.texels.size() / faces;
        const uint8_t* src = t.texels.data();
        uint32_t lw = w, lh = h;
        size_t pos = 0;
        while (pos < perFace) {
            size_t n = levelSize(fmt, lw, lh);
            if (n == 0 || pos + n > perFace) break;
            levels.emplace_back(src + pos, src + pos + n);
            pos += n;
            if (lw == 1 && lh == 1) break;
            lw = std::max(1u, lw / 2); lh = std::max(1u, lh / 2);
        }
        if (!levels.empty()) {
            glTex->uploadCompressed(levels, w, h, internal, bs);
            glTex->setWrap(false, false, true);
            GLuint id = glTex->id();
            ownedTextures_.push_back(std::move(glTex));
            registerTexture(t, id);
            return id;
        }
    }

    auto facesDecoded = decode(t);
    if (facesDecoded.empty()) return findNamedTexture(t.name);
    if (cube) {
        std::vector<std::vector<uint8_t>> faceBase;
        for (uint32_t f = 0; f < faces; ++f) {
            if (f < facesDecoded.size() && !facesDecoded[f].empty()) faceBase.push_back(facesDecoded[f][0].rgba);
            else faceBase.push_back(std::vector<uint8_t>(size_t(w) * h * 4, 255));
        }
        glTex->uploadCubeLevels(w, h, faceBase);
        // track cube map ids (set after upload)
    } else {
        std::vector<std::vector<uint8_t>> levels;
        for (const Level& l : facesDecoded[0]) levels.push_back(l.rgba);
        if (levels.empty()) levels.push_back(std::vector<uint8_t>(size_t(w) * h * 4, 255));
        if (levels.size() == 1) { glTex->uploadRgba8(w, h, levels[0].data()); glTex->generateMipmaps(); }
        else glTex->uploadLevels(levels, w, h);
    }
    glTex->setWrap(false, false, true);
    GLuint id = glTex->id();
    if (cube) cubeTextureIds_.insert(id);
    ownedTextures_.push_back(std::move(glTex));
    registerTexture(t, id);
    return id;
}

// ---------------- scene ----------------

namespace {

void patchU32(std::vector<uint8_t>& raw, size_t off, uint32_t add) {
    if (raw.size() < off + 4) return;
    uint32_t v; std::memcpy(&v, raw.data() + off, 4); v += add; std::memcpy(raw.data() + off, &v, 4);
}

// Append `src` scene into `dst`, reindexing draws/geometry/shaders/textures.
void mergeSceneFile(SceneFile& dstSf, SceneFile& srcSf) {
    Scene& dst = dstSf.scene;
    Scene& src = srcSf.scene;
    uint32_t shaderOffset = uint32_t(dstSf.shaders.size());
    uint32_t drawOffset   = uint32_t(dst.draws.size());
    uint32_t geomOffset   = uint32_t(dst.geometry.size());
    uint32_t texOffset    = uint32_t(dstSf.textures.size());

    // geometry references shader; shader appended
    for (Geometry& g : src.geometry) { patchU32(g.raw, 1, shaderOffset); }
    // draws reference geometry + scene textures
    for (Draw& d : src.draws) {
        patchU32(d.raw, 0, geomOffset);
        for (size_t slot = 0; slot < 64; ++slot) {
            size_t off = 4 + slot * 4;
            if (d.raw.size() < off + 4) break;
            int32_t v; std::memcpy(&v, d.raw.data() + off, 4);
            if (v >= 0) { v += int32_t(texOffset); std::memcpy(d.raw.data() + off, &v, 4); }
        }
    }
    // items reference draws
    std::vector<Group> extraGroups = src.groups;
    for (Group& grp : extraGroups)
        for (Item5& it : grp.items) it.v[0] += drawOffset;

    dst.geometry.insert(dst.geometry.end(), src.geometry.begin(), src.geometry.end());
    dst.draws.insert(dst.draws.end(), src.draws.begin(), src.draws.end());
    dst.groups.insert(dst.groups.end(), extraGroups.begin(), extraGroups.end());
    dstSf.shaders.insert(dstSf.shaders.end(), srcSf.shaders.begin(), srcSf.shaders.end());
    dstSf.textures.insert(dstSf.textures.end(), srcSf.textures.begin(), srcSf.textures.end());
    dstSf.textures182.insert(dstSf.textures182.end(), srcSf.textures182.begin(), srcSf.textures182.end());
    dst.lights.insert(dst.lights.end(), src.lights.begin(), src.lights.end());
    // Mirrors reference draws and their visibility sets hold draw indices.
    for (Mirror m : srcSf.mirrors) {
        for (Visibility& vis : m.sets)
            for (Group& grp : vis.groups)
                for (Item5& it : grp.items) it.v[0] += drawOffset;
        dstSf.mirrors.push_back(std::move(m));
    }
}

}  // namespace

gl::Mesh* SushiEngine::sceneMesh(size_t geom, size_t vb) {
    uint64_t key = (uint64_t(geom) << 32) | uint64_t(vb);
    auto it = sceneMeshCache_.find(key);
    if (it != sceneMeshCache_.end()) return it->second.get();
    if (geom >= scene_.geometry.size()) return nullptr;
    const Geometry& g = scene_.geometry[geom];
    const Chunk& chunk = g.chunk;
    if (chunk.streams.empty()) return nullptr;
    std::vector<gl::CanonicalVertex> verts;
    std::vector<uint32_t> indices;
    if (!sceneChunkStreamToCanonical(chunk, 0, vb, 0, verts, indices)) return nullptr;
    int ibIdx = chunk.streams[0].indexBufferOf(vb);
    if (ibIdx < 0 || size_t(ibIdx) >= chunk.indices.size()) return nullptr;
    indices = chunk.indices[size_t(ibIdx)].second;
    auto mesh = std::make_unique<gl::Mesh>();
    mesh->upload(verts, indices);
    gl::Mesh* ptr = mesh.get();
    sceneMeshCache_[key] = std::move(mesh);
    return ptr;
}

bool SushiEngine::loadScene(Archive& arc, const std::string& name, std::string& err) {
    dynamicArc_ = &arc;
    std::string path = "Scenes/" + name + ".ati";
    std::vector<uint8_t> data;
    if (!arc.read(path, data)) { err = "no scene " + name; return false; }
    SceneFile sf;
    try { sf = readSceneFile(data); }
    catch (const std::exception& e) { err = name + ": " + e.what(); return false; }
    sceneFile_ = std::move(sf);
    sceneLoaded_ = true;
    sceneName_ = name;
    sceneMeshCache_.clear();
    sceneTexIds_.clear();

    rebuildSceneResources();
    applyAllPassStates_ = arc.contains("Shaders/ToyShop/iHDR.shl");
    preloadMaterialHints(arc);
    loadSdsScripts(arc);
    return true;
}

bool SushiEngine::loadSceneExtra(Archive& arc, const std::string& name, std::string& err) {
    if (name.empty()) return true;
    std::string path = "Scenes/" + name + ".ati";
    std::vector<uint8_t> data;
    if (!arc.read(path, data)) { err = "no scene " + name; return false; }
    SceneFile extra;
    try { extra = readSceneFile(data); }
    catch (const std::exception& e) { err = name + ": " + e.what(); return false; }
    mergeSceneFile(sceneFile_, extra);
    rebuildSceneResources();
    preloadMaterialHints(arc);
    return true;
}

void SushiEngine::rebuildSceneResources() {
    if (sceneTexIds_.size() < sceneFile_.textures.size()) sceneTexIds_.resize(sceneFile_.textures.size(), 0);
    for (size_t i = 0; i < sceneFile_.textures.size(); ++i) {
        if (sceneTexIds_[i] != 0) continue;   // already uploaded (0 = not yet tried)
        const RawTextureEntry& raw = sceneFile_.textures[i];
        if (raw.raw.empty() && raw.texels.empty()) { sceneTexIds_[i] = -1; continue; }
        SushiTexture t;
        t.raw = raw.raw;
        t.texels = raw.texels;
        t.name = Reader::cstr(raw.raw.data(), 0x100);
        try { sceneTexIds_[i] = long(uploadSushiTexture(t)); }
        catch (const std::exception& e) { sceneTexIds_[i] = -1; std::fprintf(stderr, "scene texture %s: %s\n", t.name.c_str(), e.what()); }
    }
    std::vector<long>& sceneTexIds = sceneTexIds_;

    sceneBaseSlot_.assign(scene_.draws.size(), -1);
    sceneBaseTex_.assign(scene_.draws.size(), 0);
    sceneSlotTex_.assign(scene_.draws.size(), {});
    sceneLightTex_.assign(scene_.draws.size(), 0);
    sceneBumpTex_.assign(scene_.draws.size(), 0);
    sceneCubeTex_.assign(scene_.draws.size(), 0);
    sceneGlossTex_.assign(scene_.draws.size(), 0);
    scenePuddleTex_.assign(scene_.draws.size(), 0);
    for (size_t di = 0; di < scene_.draws.size(); ++di) {
        const Draw& d = scene_.draws[di];
        size_t gi = d.geometry();
        if (gi >= scene_.geometry.size()) continue;
        const Geometry& g = scene_.geometry[gi];
        size_t shi = g.shader();
        if (shi >= sceneFile_.shaders.size()) continue;
        const ShaderRec& sh = sceneFile_.shaders[shi];
        std::vector<GLuint>& slotTex = sceneSlotTex_[di];
        slotTex.assign(sh.header.textures.size(), 0);
        for (size_t slot = 0; slot < sh.header.textures.size(); ++slot) {
            long tid = d.texture(slot);
            if (tid >= 0 && size_t(tid) < sceneTexIds.size() && sceneTexIds[size_t(tid)] > 0)
                slotTex[slot] = GLuint(sceneTexIds[size_t(tid)]);
        }
        int baseSlot = findBaseSlot(sh.header);
        sceneBaseSlot_[di] = baseSlot;
        if (baseSlot >= 0 && size_t(baseSlot) < slotTex.size()) sceneBaseTex_[di] = slotTex[size_t(baseSlot)];
        int lightSlot = findLightmapSlot(sh.header);
        if (lightSlot >= 0 && size_t(lightSlot) < slotTex.size()) sceneLightTex_[di] = slotTex[size_t(lightSlot)];
        int bumpSlot = findBumpSlot(sh.header);
        if (bumpSlot >= 0 && size_t(bumpSlot) < slotTex.size()) sceneBumpTex_[di] = slotTex[size_t(bumpSlot)];
        int cubeSlot = findCubeSlot(sh.header);
        if (cubeSlot >= 0 && size_t(cubeSlot) < slotTex.size()) sceneCubeTex_[di] = slotTex[size_t(cubeSlot)];
        int glossSlot = findSlotNames(sh.header, {"tSpec", "tSpecular", "tGloss"});
        if (glossSlot >= 0 && size_t(glossSlot) < slotTex.size()) sceneGlossTex_[di] = slotTex[size_t(glossSlot)];
        int puddleSlot = findSlotNames(sh.header, {"tPuddleMap", "tPuddleMask"});
        if (puddleSlot >= 0 && size_t(puddleSlot) < slotTex.size()) scenePuddleTex_[di] = slotTex[size_t(puddleSlot)];
    }

    sceneItems_.clear();
    // Mirror surfaces are parsed but not spliced into the main list yet: their
    // original transparent ordering is not reproduced and tested frames got
    // worse when they were drawn first.
    for (const Group& grp : scene_.groups) {
        for (const Item5& it : grp.items) {
            size_t draw = it.v[0];
            if (draw >= scene_.draws.size()) continue;
            size_t gi = scene_.draws[draw].geometry();
            if (gi >= scene_.geometry.size()) continue;
            SceneItem si;
            si.draw = draw;
            si.vb = it.v[2];
            si.start = it.v[3];
            si.count = it.v[4];
            sceneItems_.push_back(si);
        }
    }
    sceneCenter = glm::vec3(0.0f);

    // Upload each item's geometry once, then drop CPU copies. The GL meshes in
    // sceneMeshCache_ are the render source from here on.
    for (const SceneItem& it : sceneItems_) {
        if (it.draw < scene_.draws.size()) sceneMesh(scene_.draws[it.draw].geometry(), it.vb);
    }
    for (Geometry& g : scene_.geometry) {
        for (ChunkStream& st : g.chunk.streams) { st.buffers.clear(); st.elements.clear(); }
        g.chunk.indices.clear();
        g.table25.clear();
    }
    for (size_t i = 0; i < sceneFile_.textures.size(); ++i) {
        if (i < sceneTexIds_.size() && sceneTexIds_[i] != 0) { sceneFile_.textures[i].raw.clear(); sceneFile_.textures[i].texels.clear(); }
    }
}

// ---------------- objects ----------------

bool SushiEngine::loadObjects(Archive& arc, const std::string& set, std::string& err) {
    dynamicArc_ = &arc;
    std::string iniPath = "Objects/" + set + ".ini";
    std::vector<uint8_t> iniData;
    if (!arc.read(iniPath, iniData)) { err = "no Objects/" + set + ".ini"; return false; }
    std::string iniText(iniData.begin(), iniData.end());

    std::vector<std::string> lines;
    {
        std::vector<std::string> raw;
        std::string cur;
        for (char c : iniText) { if (c == '\n') { raw.push_back(cur); cur.clear(); } else cur.push_back(c); }
        raw.push_back(cur);
        bool firstLine = true;
        for (auto& l : raw) {
            if (firstLine) { firstLine = false; continue; }
            size_t cpos = l.find("//");
            if (cpos != std::string::npos) l = l.substr(0, cpos);
            size_t a = l.find_first_not_of(" \t\r");
            if (a == std::string::npos) continue;
            size_t z = l.find_last_not_of(" \t\r");
            std::string t = l.substr(a, z - a + 1);
            if (!t.empty()) lines.push_back(t);
        }
    }

    std::unordered_map<std::string, size_t> modelCache;
    std::unordered_map<std::string, std::shared_ptr<Clip>> particleClips;
    auto findParticleClip = [&](const std::string& name) -> std::shared_ptr<Clip> {
        std::string key = lower(name);
        auto it = particleClips.find(key);
        if (it != particleClips.end()) return it->second;
        std::vector<uint8_t> data;
        if (!arc.read("Objects/" + name, data)) return nullptr;
        try {
            Animation a = readAnimation(data);
            auto clip = std::make_shared<Clip>(a);
            particleClips[key] = clip;
            return clip;
        } catch (const std::exception& e) {
            std::fprintf(stderr, "particle animation %s: %s\n", name.c_str(), e.what());
            return nullptr;
        }
    };

    for (const std::string& line : lines) {
        if (line.rfind("PG_Global", 0) == 0) {
            std::vector<std::string> toks = tokenize(line);
            std::string spg;
            if (!findExt(toks, ".spg", spg)) { err = "bad particle line " + line; return false; }
            float start = moment(line, "Start", 0.0f);
            float end = moment(line, "End", 1e30f);
            std::vector<uint8_t> data;
            if (!arc.read("Objects/" + spg, data)) { err = "no Objects/" + spg; return false; }
            std::vector<particles::Source> sources;
            try { sources = particles::readParticles(data); }
            catch (const std::exception& e) { err = spg + ": " + e.what(); return false; }
            for (size_t k = 0; k < sources.size(); ++k) {
                particles::Source& source = sources[k];
                // Animations named anywhere in the system text.
                std::function<void(const particles::Node&)> collect = [&](const particles::Node& n) {
                    for (const std::string& w : n.words) {
                        std::string lw = lower(w);
                        if (lw.size() >= 4 && lw.compare(lw.size() - 4, 4, ".sa2") == 0) findParticleClip(w);
                    }
                    for (const particles::Node& c : n.children) collect(c);
                };
                collect(source.text);
                auto lookup = [&](const std::string& name) { return findParticleClip(name); };

                ParticleInstance inst;
                uint32_t seed = (0x9e3779b9u * uint32_t(particleSets_.size() * 16 + k + 1)) | 1u;
                inst.system = std::make_unique<particles::System>(source, start, end, seed, lookup);
                const particles::Node* shaderNode = source.text.child("Shader");
                if (shaderNode && shaderNode->words.size() > 1) inst.shader = shaderNode->words[1];
                {
                    particles::ShaderKind kind = particles::shaderKindForName(inst.shader);
                    inst.splash = kind == particles::ShaderKind::Splash || kind == particles::ShaderKind::SplashAdditive;
                    inst.droplets = kind == particles::ShaderKind::Droplets;
                    inst.texAnim = lower(inst.shader).find("pbbtexanimtranslucent") != std::string::npos;
                    inst.additive = kind == particles::ShaderKind::SplashAdditive;
                }
                int bestColor = -1, bestMask = -1;
                for (size_t ti = 0; ti < source.textures.size() && ti < source.header.textures.size(); ++ti) {
                    GLuint id = 0;
                    try { id = uploadSushiTexture(source.textures[ti]); }
                    catch (const std::exception& e) { std::fprintf(stderr, "particle texture: %s\n", e.what()); }
                    const std::string slot = lower(source.header.textures[ti].second);
                    TexFormat fmt = source.textures[ti].format();
                    bool mask = fmt == TexFormat::L8 || fmt == TexFormat::Ati1n;
                    bool color = !mask && fmt != TexFormat::Ati2n && !source.textures[ti].isCube();
                    if (fmt == TexFormat::Ati2n) inst.bumpTexture = id;
                    else if (source.textures[ti].isCube()) inst.envTexture = id;
                    else if (mask) {
                        int score = slot == "tbase" ? 3 : slot == "topacity" ? 2 : 1;
                        if (score > bestMask) { bestMask = score; inst.maskTexture = id; }
                    } else if (color) {
                        int score = slot == "tlightmap" ? 3 : slot == "tbase" ? 2 : 1;
                        if (score > bestColor) { bestColor = score; inst.colorTexture = id; }
                    }
                }
                particleSets_.push_back(std::move(inst));
            }
            continue;
        }
        bool global = line.rfind("Global", 0) == 0 || line.rfind("SGlobal", 0) == 0;
        if (!global) { err = "unknown object " + line; return false; }

        float start = moment(line, "Start", 0.0f);
        float end = moment(line, "End", 1e30f);
        std::vector<std::string> toks = tokenize(line);
        std::string so, sa;
        if (!findExt(toks, ".so2", so)) { err = "bad line " + line; return false; }
        if (!findExt(toks, ".sa2", sa)) { err = "bad line " + line; return false; }

        // animation data per instance
        Animation anim;
        {
            std::vector<uint8_t> saData;
            if (!arc.read("Objects/" + sa, saData)) { err = "no Objects/" + sa; return false; }
            try { anim = readAnimation(saData); }
            catch (const std::exception& e) { err = sa + ": " + e.what(); return false; }
        }

        std::string key = lower(so);
        bool ownMorph = !anim.morphMeshes.empty();
        if (ownMorph) key += "|" + lower(sa);   // morph meshes are per animation
        size_t modelIdx;
        auto cached = modelCache.find(key);
        if (cached != modelCache.end()) modelIdx = cached->second;
        else {
            std::vector<uint8_t> soData;
            if (!arc.read("Objects/" + so, soData)) { err = "no Objects/" + so; return false; }
            Object obj;
            try { obj = readObject(soData); }
            catch (const std::exception& e) { err = so + ": " + e.what(); return false; }
            auto model = std::make_unique<Model>();
            model->name = so;
            model->morph = ownMorph;
            // Take ownership instead of copying: the animation/object is local
            // to this instance and its mesh data is not read again.
            model->meshes = ownMorph ? std::move(anim.morphMeshes) : std::move(obj.meshes);

            std::vector<GLuint> texIds(obj.textures.size(), 0);
            for (size_t i = 0; i < obj.textures.size(); ++i) {
                try { texIds[i] = uploadSushiTexture(obj.textures[i]); }
                catch (const std::exception& e) { std::fprintf(stderr, "obj texture %s: %s\n", obj.textures[i].name.c_str(), e.what()); }
            }
            model->textures = texIds;
            if (obj.bounds.size() >= 36) {
                model->center = glm::vec3(Reader::f32_at(obj.bounds.data(), 24), Reader::f32_at(obj.bounds.data(), 28),
                                          Reader::f32_at(obj.bounds.data(), 32));
            }
            if (obj.bounds.size() >= 40) model->radius = Reader::f32_at(obj.bounds.data(), 36);
            for (const Mesh& m : model->meshes) {
                size_t saIdx = 0;
                if (!m.streamMaps.empty() && !m.streamMaps[0].empty() && m.streamMaps[0][0] < m.streamArrays.size())
                    saIdx = m.streamMaps[0][0];
                model->subdraws.push_back(scanMeshDraws(m, saIdx));
            }
            models_.push_back(std::move(model));
            modelIdx = models_.size() - 1;
            modelCache[key] = modelIdx;
        }

        std::string name;
        size_t npos = line.find("Name(");
        if (npos != std::string::npos) {
            size_t close = line.find(')', npos);
            name = trim(line.substr(npos + 5, close == std::string::npos ? std::string::npos : close - npos - 5));
        }
        if (name.empty()) name = so.substr(0, so.find('.'));

        Instance inst;
        inst.name = name;
        inst.model = modelIdx;
        inst.clip = Clip(anim);
        inst.start = start;
        inst.end = end;
        inst.normal = line.find("NoNormal") == std::string::npos;
        inst.reflect = line.find("NoReflect") == std::string::npos;
        instances_.push_back(std::move(inst));
    }
    preloadMaterialHints(arc);
    return true;
}

void SushiEngine::preloadMaterialHints(Archive& arc) {
    // The archive is released after loading, so read pass-state hints for the
    // shaders that need them while it is still open. The cache is reused by
    // collectCalls during rendering.
    auto load = [&](const std::string& name) {
        if (name.empty()) return;
        if (!applyAllPassStates_ && !shaders::usesMaterialHints(shaders::classifyShader(name).mode)) return;
        materialHints(arc, name);
    };
    for (const ShaderRec& sh : sceneFile_.shaders) {
        std::string name = sh.raw.empty() ? "" : Reader::cstr(sh.raw.data(), sh.raw.size());
        load(name);
    }
    for (const auto& model : models_)
        for (const Mesh& m : model->meshes)
            load(m.shader);
}


void SushiEngine::loadSdsScripts(Archive& arc) {
    if (sdsRuntime_) return;
    auto rt = std::make_unique<sds::Runtime>();
    std::string err;
    if (!rt->open(screenWidth_, screenHeight_, err)) {
        std::fprintf(stderr, "[sds] %s\n", err.c_str());
        return;
    }
    rt->setWorldTime(0.0);
    if (arc.contains("Scripts/Normal.sds")) {
        if (!rt->runScript(arc, "Scripts/Normal.sds", err)) {
            std::fprintf(stderr, "[sds] %s\n", err.c_str());
        }
    } else {
        // Demos without Normal.sds (Double Cross) still get their scripts
        // parsed and executed so missing bindings are visible.
        for (const std::string& name : arc.names()) {
            if (name.size() < 4 || lower(name.substr(name.size() - 4)) != ".sds") continue;
            std::string e;
            if (!rt->runScript(arc, name, e)) std::fprintf(stderr, "[sds] %s\n", e.c_str());
        }
    }
    std::fprintf(stderr, "[sds] targets=%zu commands=%zu params=%zu unknown=%zu\n",
                 rt->graph().targets().size(), rt->graph().commands().size(),
                 rt->params().values().size(), rt->unknownCalls().size());
    sdsRuntime_ = std::move(rt);
}

void SushiEngine::assignDrawLights(DrawCall& call, const glm::vec3& center, float radius) const {
    // Mirror the original object-ambient selection: lights that reach the
    // object's bounding sphere, in scene order, up to the three supported by
    // the GLSL120 scene shader.
    call.lightCount = 0;
    for (const Light& l : scene_.lights) {
        if (call.lightCount >= 3) break;
        const SceneLightInfo info = lightAt(l);
        if (!info.objectAmbient) continue;
        if (!info.always && lightReach(info, center, radius) <= 0.0f) continue;
        DrawLight& dl = call.lights[call.lightCount++];
        const float invRange = info.range > 1e-4f ? 1.0f / info.range : 1e30f; // 1/range, as ObjectAmbientPos.w
        const float cosOuter = std::cos(glm::radians(info.cone * 0.5f));
        const float cosInner = std::cos(glm::radians(info.inner * 0.5f));
        const float maskD = info.diffuse ? 1.0f : 0.0f;
        const float maskS = info.specular ? 1.0f : 0.0f;
        dl.pos = glm::vec4(info.position, invRange);
        dl.color = glm::vec4(info.color * info.intensity * 0.5f, 0.0f);
        dl.params = glm::vec4(info.cone, info.inner, cosOuter, cosInner);
        dl.dir = glm::vec4(info.direction, info.extra);
        dl.components = glm::vec4(maskD, maskS, cosOuter, cosInner);
        dl.diffuseColor = info.color * (info.intensity * 0.5f * maskD);
        dl.specularColor = info.color * (info.intensity * 0.5f * maskS);
    }
    if (call.lightCount != 0) return;

    // No object-ambient light reaches this draw. Keep one fallback light so
    // surfaces are not crushed to black, but scale it like the original.
    SceneLightInfo fallback;
    bool have = false;
    float bestStrength = 0.0f;
    for (const Light& l : scene_.lights) {
        const SceneLightInfo info = lightAt(l);
        if (info.objectAmbient) continue;
        const float strength = glm::length(info.color) * info.intensity;
        if (strength > bestStrength) { bestStrength = strength; fallback = info; have = true; }
    }
    if (!have) {
        fallback.color = glm::vec3(1.0f);
        fallback.intensity = 0.5f;
        fallback.direction = glm::length(lightDir) > 1e-6f ? glm::normalize(lightDir) : glm::vec3(0, -1, 0);
        fallback.position = sceneCenter - fallback.direction * sceneRadius;
        fallback.range = sceneRadius * 4.0f;
        fallback.cone = 90.0f;
        fallback.inner = 45.0f;
    }
    DrawLight& dl = call.lights[call.lightCount++];
    const float invRange = fallback.range > 1e-4f ? 1.0f / fallback.range : 1e30f;
    const float cosOuter = std::cos(glm::radians(fallback.cone * 0.5f));
    const float cosInner = std::cos(glm::radians(fallback.inner * 0.5f));
    dl.pos = glm::vec4(fallback.position, invRange);
    dl.color = glm::vec4(fallback.color * fallback.intensity * 0.5f, 0.0f);
    dl.params = glm::vec4(fallback.cone, fallback.inner, cosOuter, cosInner);
    dl.dir = glm::vec4(fallback.direction, fallback.extra);
    dl.components = glm::vec4(fallback.diffuse ? 1.0f : 0.0f, fallback.specular ? 1.0f : 0.0f, cosOuter, cosInner);
    dl.diffuseColor = fallback.color * (fallback.intensity * 0.5f * (fallback.diffuse ? 1.0f : 0.0f));
    dl.specularColor = fallback.color * (fallback.intensity * 0.5f * (fallback.specular ? 1.0f : 0.0f));
}

// ---------------- GPU subdraw meshes ----------------

gl::Mesh* SushiEngine::objSubdrawMesh(size_t modelIdx, size_t meshIdx, const SubDraw& sub, uint32_t& startOut, uint32_t& countOut, int frame) {
    if (modelIdx >= models_.size()) return nullptr;
    const Model& model = *models_[modelIdx];
    if (meshIdx >= model.meshes.size()) return nullptr;
    const Mesh& m = model.meshes[meshIdx];

    size_t vbGlobal = size_t(sub.vbGlobal);
    size_t ibSlot = size_t(sub.ibSlot);
    const size_t mapIndex = sub.mapIndex;
    if (!m.streamArrays.empty()) {
        size_t saIdx = 0;
        if (!m.streamMaps.empty() && !m.streamMaps[0].empty() && m.streamMaps[0][0] < m.streamArrays.size())
            saIdx = m.streamMaps[0][0];
        const StreamArray& sa = m.streamArrays[saIdx];
        size_t mapSlot = size_t(sub.vbSlot);
        if (mapSlot < sa.vertexBuffers.size()) vbGlobal = sa.vertexBuffers[mapSlot];
        else if (!sa.vertexBuffers.empty()) vbGlobal = sa.vertexBuffers[0];
        if (mapSlot < sa.offsets.size()) ibSlot = sa.offsets[mapSlot];
        else if (!sa.offsets.empty()) ibSlot = sa.offsets[0];
    }

    uint64_t key = (uint64_t(modelIdx & 0xfff) << 52) | (uint64_t(std::max(0, frame) & 0x3ff) << 42) |
                   (uint64_t(meshIdx & 0x3ff) << 32) | (uint64_t(vbGlobal & 0xfff) << 20) | (uint64_t(ibSlot & 0xfff) << 8) |
                   (uint64_t(mapIndex & 0xf) << 4) | uint64_t(sub.vbSlot & 0xf);
    auto it = objMeshCache_.find(key);
    if (it != objMeshCache_.end()) { startOut = sub.start; countOut = sub.count; return it->second.get(); }

    std::vector<gl::CanonicalVertex> verts;
    const bool multiStream = mapIndex < m.streamMaps.size() && m.streamMaps[mapIndex].size() > 1;
    if (multiStream) {
        if (!meshStreamToCanonicalMap(m, mapIndex, size_t(sub.vbSlot), frame, verts)) return nullptr;
    } else if (!meshStreamToCanonicalFrame(m, vbGlobal, frame, verts)) {
        return nullptr;
    }
    std::vector<uint32_t> indices;
    if (ibSlot < m.indexBuffers.size()) indices = m.indexBuffers[ibSlot].indices;
    else if (!m.indexBuffers.empty()) indices = m.indexBuffers[0].indices;
    else return nullptr;

    auto mesh = std::make_unique<gl::Mesh>();
    mesh->upload(verts, indices);
    gl::Mesh* ptr = mesh.get();
    objMeshCache_[key] = std::move(mesh);
    startOut = sub.start;
    countOut = sub.count;
    return ptr;
}

gl::Mesh* SushiEngine::objMesh(size_t modelIdx, size_t meshIdx, size_t vbGlobal, size_t ibSlot, uint32_t& startOut, uint32_t& countOut) {
    SubDraw sub; sub.vbGlobal = int(vbGlobal); sub.ibSlot = int(ibSlot); sub.start=0; sub.count=0;
    return objSubdrawMesh(modelIdx, meshIdx, sub, startOut, countOut);
}

// ---------------- draw collection ----------------

std::vector<DrawCall> SushiEngine::collectCalls(float time, const glm::vec3& camPos, const std::vector<DrawCall>& extra) const {
    // Const-correct render uses non-const sceneMesh in render(); collectCalls builds call list minus meshes.
    (void)camPos;
    std::vector<DrawCall> calls;
    calls.insert(calls.end(), extra.begin(), extra.end());
    (void)time;
    return calls;
}

void SushiEngine::sceneLighting(float time, glm::vec3& lightDirOut, glm::vec3& lightColorOut, glm::vec3& ambientOut) {
    (void)time;
    lightDirOut = lightDir;
    if (glm::length(lightDirOut) > 1e-6f) lightDirOut = glm::normalize(lightDirOut); else lightDirOut = glm::vec3(0, -1, 0);
    // The original engine stores light colors at half scale (Light::shade).
    lightColorOut = lightColor * 0.5f;
    ambientOut = ambient;
    lightPositional_ = false;
    lightSpot_ = false;
    if (!scene_.lights.empty()) {
        size_t chosen = scene_.lights.size();
        float chosenStrength = 0.0f;
        for (size_t i = 0; i < scene_.lights.size(); ++i) {
            const SceneLightInfo info = lightAt(scene_.lights[i]);
            float strength = glm::length(info.color) * info.intensity;
            if (strength > chosenStrength) { chosenStrength = strength; chosen = i; }
        }
        if (chosen < scene_.lights.size() && chosenStrength > 1e-4f) {
            const SceneLightInfo info = lightAt(scene_.lights[chosen]);
            lightDirOut = info.direction;
            lightColorOut = info.color * info.intensity * 0.5f;
            lightPositional_ = true;
            lightSpot_ = info.spot;
            lightPos_ = info.position;
            lightCone_ = info.cone > 0.0f ? info.cone : 90.0f;
            lightInner_ = info.inner > 0.0f ? info.inner : lightCone_ * 0.5f;
            lightRange_ = info.range > 1.0f ? info.range : 1e6f;
        }
    }
}

bool SushiEngine::pickShadowLight(float time, glm::vec3& pos, glm::vec3& dir, float& range) const {
    (void)time;
    if (!scene_.lights.empty()) {
        for (const Light& l : scene_.lights) {
            SceneLightInfo info = lightAt(l);
            if (info.intensity * glm::length(info.color) < 1e-6f) continue;
            pos = info.position; dir = info.direction; range = info.range > 1.0f ? info.range : sceneRadius; return true;
        }
    }
    // fallback sun-like light
    dir = lightDir;
    pos = sceneCenter - glm::normalize(dir) * sceneRadius;
    range = sceneRadius * 4.0f;
    return true;
}

SushiEngine::ShaderHints SushiEngine::dynamicShaderHints(Archive& arc, const std::string& shaderName) {
    ShaderHints h;
    if (!dynamicShaders || shaderName.empty()) return h;
    const std::string key = lower(shaderName);
    auto it = shaderHints_.find(key);
    if (it != shaderHints_.end()) return it->second;
    h = shaders::readShaderHints(arc, shaderName, true);
    shaderHints_[key] = h;
    return h;
}

SushiEngine::ShaderHints SushiEngine::materialHints(Archive& arc, const std::string& shaderName) {
    ShaderHints h;
    if (shaderName.empty()) return h;
    const std::string key = lower(shaderName);
    auto it = materialHints_.find(key);
    if (it != materialHints_.end()) return it->second;
    h = shaders::readShaderHints(arc, shaderName);
    materialHints_[key] = h;
    return h;
}

// ---------------- shadow render ----------------

void SushiEngine::renderShadowPass(const std::vector<DrawCall>& shadowCalls, const glm::mat4& lightViewProj) {
    if (!shadowFbo_ || !shadowFbo_->valid() || shadowSize_ <= 0) return;
    shadowFbo_->bind();
    int sz = shadowSize_;
    glViewport(0, 0, sz, sz);
    GLenum e = glGetError();
    if (e) {
        if (!shadowErrorLogged_) { std::fprintf(stderr, "[shadow] GL error 0x%x after viewport; skipping shadow pass\n", e); shadowErrorLogged_ = true; }
        shadowFbo_->unbind();
        return;
    }
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    e = glGetError();
    if (e) {
        if (!shadowErrorLogged_) { std::fprintf(stderr, "[shadow] GL error 0x%x after clear; skipping shadow pass\n", e); shadowErrorLogged_ = true; }
        shadowFbo_->unbind();
        return;
    }
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    renderCalls(shadowCalls, true, lightViewProj, glm::mat4(1.0f), glm::vec3(0.0f), glm::vec3(0.0f, -1.0f, 0.0f),
                glm::vec3(1.0f), glm::vec3(0.0f), 0, false, false);
    // renderCalls filters transparent; shadow calls pre-filtered
    shadowFbo_->unbind();
}

// ---------------- per-call rendering ----------------

void SushiEngine::renderCalls(const std::vector<DrawCall>& calls, bool shadowPass, const glm::mat4& viewProj,
                              const glm::mat4& shadowMatrix, const glm::vec3& camPos, const glm::vec3& lightDirIn,
                              const glm::vec3& lightColorIn, const glm::vec3& ambientIn, GLuint shadowTex, bool shadowsEnabled,
                              bool transparentPass) {
    if (calls.empty()) return;
    gl::Program& prog = shadowPass ? shadowProgram_ : sceneProgram_;
    prog.use();

    if (!shadowPass) {
        prog.set3f("u_camera_pos", camPos);
        prog.set3f("u_light_dir", lightDirIn);
        prog.set3f("u_light_color", lightColorIn);
        prog.set3f("u_ambient", ambientIn * ambientScale);
        prog.set3f("u_light_pos", lightPos_);
        prog.set1i("u_light_positional", lightPositional_ ? 1 : 0);
        prog.set1i("u_light_spot", lightSpot_ ? 1 : 0);
        prog.set1f("u_light_cone", lightCone_);
        prog.set1f("u_light_inner", lightInner_);
        prog.set1f("u_light_range", lightRange_);
        prog.set3f("u_specular_color", glm::vec3(1.0f));
        prog.set1f("u_shininess", 32.0f);
        prog.set1i("u_shadow_enabled", shadowsEnabled ? 1 : 0);
        prog.setMat4("u_shadow_matrix", shadowMatrix);
        prog.set1i("u_base", 0);
        prog.set1i("u_shadow", 1);
        prog.set1i("u_lightmap", 2);
        prog.set1i("u_bump", 3);
        prog.set1i("u_cube", 4);
        prog.set1i("u_reflection", 5);
        prog.set1i("u_gloss", 6);
        prog.set1i("u_puddle", 7);
        prog.set2f("u_resolution", float(renderWidth_), float(renderHeight_));
        prog.set1f("u_time", renderTime_);

        // Values mirrored from the `.sds` shaderParam table. Defaults are the
        // shipped Toy Shop FogInclude/ShaderParams constants.
        glm::vec4 fogColor(0.1849f, 0.1768f, 0.1508f, 0.0f);
        glm::vec4 fogParams(0.0f, 26407.0332f, 19851.4063f, 0.1537f);
        glm::vec4 toneA(4.0f, 0.0f, 1.3333333f, 0.3333333f);
        glm::vec4 toneB(0.1666667f, 0.1666667f, 0.1111111f, 0.7777778f);
        glm::vec4 toneDiff(0.3f, 0.7f, 1.0f, 14.0f);
        if (sdsRuntime_) {
            const sds::ScriptParams& p = sdsRuntime_->params();
            fogColor = p.vec4("vFogColor", fogColor);
            fogParams = p.vec4("vFogParams", fogParams);
            toneA = p.vec4("LightMapToneMapLerpStepHelperA", toneA);
            toneB = p.vec4("LightMapToneMapLerpStepHelperB", toneB);
            toneDiff = p.vec4("LightMapToneMapOutputLevelDifferences", toneDiff);
        }
        prog.set3f("u_fog_color", glm::vec3(fogColor));
        prog.set4f("u_fog_params", fogParams.x, fogParams.y, fogParams.z, fogParams.w);
        prog.set4f("u_lightmap_tone_helper_a", toneA.x, toneA.y, toneA.z, toneA.w);
        prog.set4f("u_lightmap_tone_helper_b", toneB.x, toneB.y, toneB.z, toneB.w);
        prog.set4f("u_lightmap_tone_output_diff", toneDiff.x, toneDiff.y, toneDiff.z, toneDiff.w);
        prog.set3f("u_emissive", glm::vec3(0.0f));
        prog.set1f("u_opacity", 1.0f);
        prog.set1i("u_shader_mode", 0);
    }

    for (const DrawCall& call : calls) {
        if (!call.mesh || call.count == 0) continue;
        if (!shadowPass && call.reflectionOnly) continue;
        if (call.transparent != transparentPass && !shadowPass) continue;

        if (!shadowPass && transparentPass) {
            if (call.blendEnabled) glBlendFunc(call.blendSrc, call.blendDst);
            else if (call.additiveBlend) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }

        if (shadowPass) prog.setMat4("u_shadow_mvp", viewProj * call.model);
        else {
            prog.setMat4("u_mvp", viewProj * call.model);
            prog.setMat4("u_model", call.model);
            prog.set1i("u_skinned", call.skinned ? 1 : 0);
            prog.set1i("u_shader_mode", int(call.shaderMode));
            prog.set1i("u_light_count", call.lightCount);
            for (int li = 0; li < 3; ++li) {
                const DrawLight& dl = call.lights[li];
                const std::string suffix = "[" + std::to_string(li) + "]";
                prog.set4f(("u_obj_light_pos" + suffix).c_str(), dl.pos.x, dl.pos.y, dl.pos.z, dl.pos.w);
                prog.set4f(("u_obj_light_color" + suffix).c_str(), dl.color.x, dl.color.y, dl.color.z, dl.color.w);
                prog.set4f(("u_obj_light_params" + suffix).c_str(), dl.params.x, dl.params.y, dl.params.z, dl.params.w);
                prog.set4f(("u_obj_light_dir" + suffix).c_str(), dl.dir.x, dl.dir.y, dl.dir.z, dl.dir.w);
                prog.set4f(("u_obj_light_components" + suffix).c_str(), dl.components.x, dl.components.y, dl.components.z, dl.components.w);
                prog.set3f(("u_obj_light_diffuse" + suffix).c_str(), dl.diffuseColor);
                prog.set3f(("u_obj_light_specular" + suffix).c_str(), dl.specularColor);
            }
            prog.set1i("u_reflection_set", call.reflectionTexture ? 1 : 0);
            prog.set1f("u_reflection_strength", call.reflectionStrength);
            prog.set3f("u_reflection_tint", call.reflectionTint);
            if (call.shaderMode == ShaderMode::FullBright) prog.set3f("u_base_color", call.baseColor);   // shader applies original `cBase * 2` + `ToneMapHDRColor`
            else if (call.shaderMode == ShaderMode::GasSignFullBright) prog.set3f("u_base_color", glm::vec3(1.0f));
            else if (call.fullBright) prog.set3f("u_base_color", call.baseColor * 0.5f);
            else prog.set3f("u_base_color", call.baseColor);
            prog.set3f("u_specular_color", call.specularColor);
            prog.set1f("u_shininess", call.shininess);
            prog.set1f("u_opacity", call.opacity);
            prog.set1i("u_texture_set", call.baseTexture ? 1 : 0);
            prog.set1i("u_lightmap_set", call.lightmapTexture ? 1 : 0);
            prog.set1i("u_bump_set", call.bumpTexture ? 1 : 0);
            prog.set1i("u_cube_set", (call.cubeTexture && cubeTextureIds_.count(call.cubeTexture)) ? 1 : 0);
            prog.set1i("u_gloss_set", call.glossTexture ? 1 : 0);
            prog.set1i("u_puddle_set", call.puddleTexture ? 1 : 0);
            prog.set1i("u_alpha_test", call.alphaTest ? 1 : 0);
            prog.set1f("u_alpha_ref", call.alphaRef);
            prog.set1f("u_bump_scale", call.bumpScale);
            prog.set1i("u_bump_xy_scale", call.bumpXyScale ? 1 : 0);
            prog.set3f("u_emissive", call.emissive);
            if (call.fullBright) {   // original `oBaseFullBrightSk`: no lights + `ToneMapHDRColor(cBase*2)` + glow
                prog.set3f("u_ambient", glm::vec3(1.0f));
                prog.set3f("u_light_color", glm::vec3(0.0f));
                prog.set1i("u_light_positional", 0);
                prog.set1i("u_shadow_enabled", 0);
                prog.set1f("u_opacity", call.opacity);
            } else {
                prog.set3f("u_ambient", ambientIn * ambientScale);
                prog.set3f("u_light_color", lightColorIn);
                prog.set1i("u_light_positional", lightPositional_ ? 1 : 0);
                prog.set1i("u_shadow_enabled", shadowsEnabled ? 1 : 0);
            }
        }

        std::vector<glm::mat4> palette(size_t(maxBones), glm::mat4(1.0f));
        size_t ncopy = std::min(call.palette.size(), palette.size());
        for (size_t k = 0; k < ncopy; ++k) palette[k] = call.palette[k];
        prog.setMat4Array("u_bones", palette);
        if (shadowPass) prog.set1i("u_skinned", call.skinned ? 1 : 0);

        if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
        GLuint baseTex = call.baseTexture ? call.baseTexture : blankTexture_;
        if (cubeTextureIds_.count(baseTex)) baseTex = blankTexture_;   // cube maps can't bind to sampler2D
        glBindTexture(GL_TEXTURE_2D, baseTex);
        if (!shadowPass) {
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, shadowsEnabled ? shadowTex : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, call.lightmapTexture ? call.lightmapTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, call.bumpTexture ? call.bumpTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE5);
            glBindTexture(GL_TEXTURE_2D, call.reflectionTexture ? call.reflectionTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_2D, call.glossTexture ? call.glossTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE7);
            glBindTexture(GL_TEXTURE_2D, call.puddleTexture ? call.puddleTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE4);
            // bind cube map; blank fallback keeps samplerCube valid on legacy drivers
            GLuint cubeTex = (call.cubeTexture && cubeTextureIds_.count(call.cubeTexture)) ? call.cubeTexture : 0;
            // if no cube map bound, bind nothing; u_cube_set=0 means it's not sampled.
            if (cubeTex) glBindTexture(GL_TEXTURE_CUBE_MAP, cubeTex);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
        }
        if (call.wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        if (call.noZWrite) glDepthMask(GL_FALSE);
        const bool disableDepth = !shadowPass && !call.depthTest;
        if (disableDepth) glDisable(GL_DEPTH_TEST);
        call.mesh->draw(call.start, call.count);
        if (disableDepth) glEnable(GL_DEPTH_TEST);
        if (call.noZWrite) glDepthMask(GL_TRUE);
        if (call.wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        
    }
}



std::pair<size_t, float> morphShapeFrame(const Mesh& m, float local) {
    if (m.frames.size() <= 1 || m.frameKeys.empty()) return {0, 0.0f};
    std::vector<double> gaps;
    gaps.reserve(m.frameKeys.size());
    for (float v : m.frameKeys) gaps.push_back(double(v));
    double total = 0.0;
    for (double v : gaps) if (v > 0.0) total += v;
    if (total < 1e-3) return {0, 0.0f};
    float shapeTime = std::fmod(std::max(0.0f, local), float(total));
    Times times(gaps);
    return times.locate(shapeTime);
}

static void blendCanonical(gl::CanonicalVertex& a, const gl::CanonicalVertex& b, float t) {
    float inv = 1.0f - t;
    for (int k = 0; k < 3; ++k) {
        a.pos[k] = a.pos[k] * inv + b.pos[k] * t;
        a.normal[k] = a.normal[k] * inv + b.normal[k] * t;
        a.tangent[k] = a.tangent[k] * inv + b.tangent[k] * t;
        a.binormal[k] = a.binormal[k] * inv + b.binormal[k] * t;
    }
    for (int k = 0; k < 2; ++k) a.uv[k] = a.uv[k] * inv + b.uv[k] * t;
    for (int k = 0; k < 2; ++k) a.uv1[k] = a.uv1[k] * inv + b.uv1[k] * t;
    for (int k = 0; k < 4; ++k) a.color[k] = a.color[k] * inv + b.color[k] * t;
}



gl::Mesh* objSubdrawMorphMesh(const Mesh& m, const SubDraw& sub, float local,
                              std::vector<std::unique_ptr<gl::Mesh>>& scratch,
                              uint32_t& startOut, uint32_t& countOut) {
    size_t vbGlobal = size_t(std::max(0, sub.vbGlobal));
    size_t ibSlot = size_t(std::max(0, sub.ibSlot));
    if (!m.streamArrays.empty()) {
        size_t saIdx = 0;
        if (!m.streamMaps.empty() && !m.streamMaps[0].empty() && m.streamMaps[0][0] < m.streamArrays.size())
            saIdx = m.streamMaps[0][0];
        const StreamArray& sa = m.streamArrays[saIdx];
        size_t mapSlot = size_t(std::max(0, sub.vbSlot));
        if (mapSlot < sa.vertexBuffers.size()) vbGlobal = sa.vertexBuffers[mapSlot];
        else if (!sa.vertexBuffers.empty()) vbGlobal = sa.vertexBuffers[0];
        if (mapSlot < sa.offsets.size()) ibSlot = sa.offsets[mapSlot];
        else if (!sa.offsets.empty()) ibSlot = sa.offsets[0];
    }

    auto shapes = morphShapeFrame(m, local);
    size_t frame = shapes.first;
    float tween = shapes.second;
    std::vector<gl::CanonicalVertex> base;
    if (!meshStreamToCanonicalFrame(m, vbGlobal, int(frame), base)) return nullptr;

    if (frame + 1 < m.frames.size()) {
        std::vector<gl::CanonicalVertex> next;
        if (meshStreamToCanonicalFrame(m, vbGlobal, int(frame + 1), next) && next.size() == base.size())
            for (size_t i = 0; i < base.size(); ++i) blendCanonical(base[i], next[i], tween);
    }

    std::vector<uint32_t> indices;
    if (ibSlot < m.indexBuffers.size()) indices = m.indexBuffers[ibSlot].indices;
    else if (!m.indexBuffers.empty()) indices = m.indexBuffers[0].indices;
    else return nullptr;

    auto mesh = std::make_unique<gl::Mesh>();
    mesh->upload(base, indices);
    gl::Mesh* ptr = mesh.get();
    scratch.push_back(std::move(mesh));
    startOut = sub.start;
    countOut = sub.count;
    return ptr;
}

namespace {
struct ParticleVertex {
    float pos[3];
    float uv[2];
    float color[4];
    float size;
    float texframe;
    float velocity[3];
};
}  // namespace

void SushiEngine::renderParticles(float time, const glm::mat4& view, const glm::mat4& projection) {
    if (particleSets_.empty()) return;
    const glm::vec3 eye = glm::vec3(glm::inverse(view)[3]);

    particleProgram_.use();
    particleProgram_.setMat4("u_view", view);
    particleProgram_.setMat4("u_projection", projection);
    particleProgram_.set1i("u_color", 0);
    particleProgram_.set1i("u_mask", 1);

    splashProgram_.use();
    splashProgram_.setMat4("u_view", view);
    splashProgram_.setMat4("u_projection", projection);
    splashProgram_.set3f("u_cam_pos", eye);
    splashProgram_.set1i("u_base", 0);
    splashProgram_.set1i("u_lightmap", 1);
    splashProgram_.set3f("u_ambient_light", glm::vec3(0.3f));
    splashProgram_.set1f("u_back_strength", 0.10f);
    splashProgram_.set1f("u_back_exp", 100.0f);
    splashProgram_.set1f("u_lightmap_strength", 0.50f);
    splashProgram_.set1f("u_lightning_strength", 1.0f);
    int ambCount = 0;
    if (sceneLoaded_) {
        for (const Light& light : scene_.lights) {
            if (ambCount >= 3 || light.raw.size() < 0x1c5 || light.raw[0x2a] != 1) continue;
            SceneLightInfo info = lightAt(light);
            splashProgram_.set4f(("u_amb_pos[" + std::to_string(ambCount) + "]").c_str(), info.position.x, info.position.y, info.position.z, 1.0f);
            glm::vec3 c = info.color * info.intensity * 0.5f;
            splashProgram_.set4f(("u_amb_color[" + std::to_string(ambCount) + "]").c_str(), c.x, c.y, c.z, 0.0f);
            splashProgram_.set4f(("u_amb_dir[" + std::to_string(ambCount) + "]").c_str(), info.direction.x, info.direction.y, info.direction.z, 0.0f);
            splashProgram_.set4f(("u_amb_cone[" + std::to_string(ambCount) + "]").c_str(),
                                 std::cos(glm::radians(info.cone * 0.5f)), std::cos(glm::radians(info.inner * 0.5f)), 1.0f, 0.0f);
            ++ambCount;
        }
    }
    splashProgram_.set1i("u_amb_count", ambCount);

    dropletsProgram_.use();
    dropletsProgram_.setMat4("u_view", view);
    dropletsProgram_.setMat4("u_projection", projection);
    dropletsProgram_.set3f("u_cam_pos", eye);
    dropletsProgram_.set1i("u_mask", 0);
    dropletsProgram_.set1i("u_bump", 1);
    dropletsProgram_.set1i("u_env", 2);
    dropletsProgram_.set1f("u_bump_scale", 1.0f);
    dropletsProgram_.set1f("u_edge_strength", 0.9f);
    dropletsProgram_.set1f("u_edge_bias", 0.2f);
    dropletsProgram_.set1f("u_reflection_scale", 0.25f);
    dropletsProgram_.set1f("u_refraction_scale", 0.75f);
    dropletsProgram_.set1f("u_air_ir", 1.003f);
    dropletsProgram_.set1f("u_water_ir", 1.33f);

    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    for (ParticleInstance& inst : particleSets_) {
        if (!inst.system || !inst.system->go(time)) continue;
        std::vector<particles::Particle>& list = inst.system->particles;
        if (list.empty()) continue;
        std::vector<const particles::Particle*> order;
        order.reserve(list.size());
        for (const particles::Particle& p : list) order.push_back(&p);
        if (inst.system->sort) {
            std::stable_sort(order.begin(), order.end(), [&](const particles::Particle* a, const particles::Particle* b) {
                return glm::dot(b->position - eye, b->position - eye) < glm::dot(a->position - eye, a->position - eye);
            });
        }
        static const float corners[4][2] = {{0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}};
        std::vector<ParticleVertex> verts;
        verts.reserve(order.size() * 4);
        inst.indices.clear();
        inst.indices.reserve(order.size() * 6);
        for (size_t i = 0; i < order.size(); ++i) {
            const particles::Particle& p = *order[i];
            for (const auto& corner : corners) {
                ParticleVertex v{};
                v.pos[0] = p.position.x; v.pos[1] = p.position.y; v.pos[2] = p.position.z;
                v.uv[0] = corner[0]; v.uv[1] = corner[1];
                v.color[0] = p.color.r; v.color[1] = p.color.g; v.color[2] = p.color.b; v.color[3] = p.color.a;
                v.size = p.size;
                v.texframe = p.texFrame;
                v.velocity[0] = p.velocity.x; v.velocity[1] = p.velocity.y; v.velocity[2] = p.velocity.z;
                verts.push_back(v);
            }
            uint32_t first = uint32_t(i * 4);
            for (uint32_t n : {0u, 1u, 2u, 0u, 2u, 3u}) inst.indices.push_back(first + n);
        }
        if (!inst.mesh) inst.mesh = std::make_unique<gl::Mesh>();
        inst.mesh->uploadRaw(verts.data(), verts.size() * sizeof(ParticleVertex), inst.indices.data(), inst.indices.size(),
                             sizeof(ParticleVertex), {{0, 3}, {2, 2}, {5, 4}, {8, 1}, {9, 1}, {6, 3}});
        glBlendFunc(GL_SRC_ALPHA, inst.additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        if (inst.splash) {
            splashProgram_.use();
            splashProgram_.set4f("u_tex_tile", inst.system->tile.x, inst.system->tile.y, 1.0f, 1.0f);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, inst.maskTexture ? inst.maskTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, inst.colorTexture ? inst.colorTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
        } else if (inst.droplets) {
            dropletsProgram_.use();
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, inst.maskTexture ? inst.maskTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, inst.bumpTexture ? inst.bumpTexture : blankTexture_);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_CUBE_MAP, inst.envTexture ? inst.envTexture : blankCubeTexture_);
            dropletsProgram_.set1i("u_env_set", inst.envTexture ? 1 : 0);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
        } else {
            particleProgram_.use();
            particleProgram_.set2f("u_tile", inst.system->tile.x, inst.system->tile.y);
            particleProgram_.set1i("u_mode", inst.texAnim ? 1 : 0);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, inst.colorTexture ? inst.colorTexture : blankTexture_);
            particleProgram_.set1i("u_color_set", inst.colorTexture ? 1 : 0);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, inst.maskTexture ? inst.maskTexture : blankTexture_);
            particleProgram_.set1i("u_mask_set", inst.maskTexture ? 1 : 0);
            if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
        }
        inst.mesh->drawAll();
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}
static bool debugLocalBounds(const Mesh& m, size_t vbGlobal, size_t frame, glm::vec3& outMin, glm::vec3& outMax, size_t& outVerts) {
    std::vector<gl::CanonicalVertex> verts;
    if (!meshStreamToCanonicalFrame(m, vbGlobal, int(frame), verts)) return false;
    if (verts.empty()) return false;
    outMin = glm::vec3(1e30f); outMax = glm::vec3(-1e30f); outVerts = verts.size();
    for (const auto& v : verts) {
        glm::vec3 p(v.pos[0], v.pos[1], v.pos[2]);
        outMin = glm::min(outMin, p); outMax = glm::max(outMax, p);
    }
    return true;
}

static glm::vec3 debugXformExtent(const glm::mat4& m, const glm::vec3& bmin, const glm::vec3& bmax) {
    glm::vec3 omin(1e30f), omax(-1e30f);
    for (int i = 0; i < 8; ++i) {
        glm::vec3 p((i & 1) ? bmax.x : bmin.x, (i & 2) ? bmax.y : bmin.y, (i & 4) ? bmax.z : bmin.z);
        glm::vec4 w = m * glm::vec4(p, 1.0f);
        glm::vec3 q(w.x, w.y, w.z);
        omin = glm::min(omin, q); omax = glm::max(omax, q);
    }
    return omax - omin;
}

static float debugMatMaxAbs(const glm::mat4& m) {
    float mx = 0.0f;
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) mx = std::max(mx, std::fabs(m[c][r]));
    return mx;
}

static bool debugMatBad(const glm::mat4& m) {
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r) { float v = m[c][r]; if (!std::isfinite(v) || std::fabs(v) > 1e6f) return true; }
    return false;
}

static bool debugMatCollapsed(const glm::mat4& m) {
    float s = 0.0f;
    for (int c = 0; c < 3; ++c) for (int r = 0; r < 3; ++r) s = std::max(s, std::fabs(m[c][r]));
    return s < 1e-7f;
}

// ---------------- full render ----------------

void SushiEngine::render(const Camera& camera, float time, int width, int height, const std::vector<DrawCall>& extraCalls) {
    if (width <= 0 || height <= 0) return;
    morphScratch_.clear();

    float aspect = float(width) / float(height);
    glm::mat4 projection = Lens::toOpenGL(lens.projection(camera.fov, aspect, aspect));
    glm::mat4 view = camera.view();
    glm::mat4 viewProj = projection * view;
    glm::vec3 camPos = camera.position;

    std::vector<DrawCall> calls;
    glm::mat4 identity(1.0f);
    std::vector<glm::mat4> idPalette(size_t(maxBones), identity);

    // scene
    if (sceneLoaded_) {
        for (const SceneItem& it : sceneItems_) {
            if (it.draw >= scene_.draws.size()) continue;
            const Draw& d = scene_.draws[it.draw];
            size_t gi = d.geometry();
            if (gi >= scene_.geometry.size()) continue;
            gl::Mesh* mesh = sceneMesh(gi, it.vb);
            if (!mesh) continue;
            DrawCall call;
            call.mesh = mesh;
            call.model = identity;
            call.palette = idPalette;
            call.skinned = false;
            call.transparent = scene_.geometry[gi].transparent();
            call.baseTexture = it.draw < sceneBaseTex_.size() ? sceneBaseTex_[it.draw] : 0;
            call.lightmapTexture = it.draw < sceneLightTex_.size() ? sceneLightTex_[it.draw] : 0;
            call.bumpTexture = it.draw < sceneBumpTex_.size() ? sceneBumpTex_[it.draw] : 0;
            call.cubeTexture = it.draw < sceneCubeTex_.size() ? sceneCubeTex_[it.draw] : 0;
            call.glossTexture = it.draw < sceneGlossTex_.size() ? sceneGlossTex_[it.draw] : 0;
            call.puddleTexture = it.draw < scenePuddleTex_.size() ? scenePuddleTex_[it.draw] : 0;
            {
                size_t shi = scene_.geometry[gi].shader();
                if (shi < sceneFile_.shaders.size()) {
                    const ShaderRec& sh = sceneFile_.shaders[shi];
                    std::string shaderName = sh.raw.empty() ? "" : Reader::cstr(sh.raw.data(), sh.raw.size());
                    const shaders::ShaderClassification classification = shaders::classifyShader(shaderName);
                    call.shaderMode = classification.mode;
                    call.bumpXyScale = classification.bumpXyScale;
                    call.fullBright = classification.fullBright;
                    call.reflectionOnly = shaders::isReflectionOnlyShader(shaderName);
                    if (dynamicShaders && dynamicArc_) {
                        ShaderHints h = dynamicShaderHints(*dynamicArc_, shaderName);
                        if (h.loaded) {
                            if (h.trans) call.transparent = true;
                            if (h.additive) { call.additiveBlend = true; call.transparent = true; }
                        }
                    }
                    if (dynamicArc_ && (applyAllPassStates_ || shaders::usesMaterialHints(call.shaderMode))) {
                        ShaderHints mh = materialHints(*dynamicArc_, shaderName);
                        if (mh.loaded) {
                            if (mh.alphaTest) { call.alphaTest = true; call.alphaRef = mh.alphaRef; }
                            if (mh.wireframe) call.wireframe = true;
                            if (mh.blend) {
                                call.transparent = true;
                                call.blendEnabled = true;
                                call.blendSrc = blendFactorToGl(mh.blendSrc);
                                call.blendDst = blendFactorToGl(mh.blendDst);
                            }
                            if (mh.additive) { call.additiveBlend = true; call.transparent = true; }
                            if (mh.noZWrite) call.noZWrite = true;
                            if (!mh.depthTest) call.depthTest = false;
                        }
                    }
                    {
                        const shaders::ShaderNameFlags flags = shaders::shaderNameFlags(shaderName);
                        if (flags.transparent) call.transparent = true;
                        if (flags.additive) { call.transparent = true; call.additiveBlend = true; }
                    }
                }
            }
            call.baseColor = paramVec(d.params, "cBaseColor", paramVec(d.params, "cDiffuseColor", glm::vec3(1.0f), time), time);
            call.specularColor = paramVec(d.params, "cSpecularColor", paramVec(d.params, "cSpecular", glm::vec3(1.0f), time), time);
            call.emissive = paramVec(d.params, "cEmissiveColor", paramVec(d.params, "cSelfIllum", paramVec(d.params, "cEmissive", glm::vec3(0.0f), time), time), time);
            call.shininess = paramFloat(d.params, "fShininess", paramFloat(d.params, "fSpecularPower", paramFloat(d.params, "specularPower", 32.0f, time), time), time);
            if (call.shininess < 1.0f) call.shininess = 32.0f;
            call.opacity = paramFloat(d.params, "fOpacity", paramFloat(d.params, "fAlpha", 1.0f, time), time);
            if (call.shaderMode == ShaderMode::SolidColor) {
                call.baseColor = paramVec(d.params, "vColor", glm::vec3(0.8f), time);
                call.specularColor = glm::vec3(0.0f); call.emissive = glm::vec3(0.0f); call.opacity = 1.0f;
            } else if (call.shaderMode == ShaderMode::WireFrame) {
                call.wireframe = true;
                call.baseColor = paramVec(d.params, "vColor", glm::vec3(1.0f), time);
                call.specularColor = glm::vec3(0.0f); call.emissive = glm::vec3(0.0f); call.opacity = 1.0f;
            } else if (call.shaderMode == ShaderMode::ToyShopBase || call.shaderMode == ShaderMode::ToyShopPuddles
                       || call.shaderMode == ShaderMode::ToyShopSidewalk) {
                call.baseColor = glm::vec3(1.0f);
                call.emissive = glm::vec3(0.0f);
                call.opacity = paramFloat(d.params, "fGlowAmount", 0.0f, time);
            } else if (call.shaderMode == ShaderMode::EnvGlass || call.shaderMode == ShaderMode::LightCone || call.shaderMode == ShaderMode::LightConeAngled) {
                call.transparent = true;
                call.additiveBlend = (call.shaderMode == ShaderMode::LightCone || call.shaderMode == ShaderMode::LightConeAngled);
            } else if (call.fullBright) {
                call.baseColor = glm::vec3(1.0f); call.specularColor = glm::vec3(0.0f); call.emissive = glm::vec3(0.0f);
                call.opacity = paramFloat(d.params, "fGlowAmount", call.shaderMode == ShaderMode::GasSignFullBright ? 1.0f : 0.0f, time);
            } else if (call.shaderMode == ShaderMode::FloorReflection) {
                call.reflectionStrength = paramFloat(d.params, "BumpStrength", 0.1f, time);
                call.specularColor = glm::vec3(0.0f); call.emissive = glm::vec3(0.0f); call.opacity = 1.0f;
            } else if (call.shaderMode == ShaderMode::TableReflection) {
                call.reflectionStrength = paramFloat(d.params, "fBumpStrength", 0.05f, time);
                call.reflectionTint = paramVec(d.params, "cGlow", glm::vec3(0.4f), time);
                call.specularColor = glm::vec3(0.0f); call.emissive = glm::vec3(0.0f); call.opacity = 1.0f;
            } else if (call.shaderMode == ShaderMode::LightCone || call.shaderMode == ShaderMode::LightConeAngled) {
                call.baseColor = glm::vec3(1.0f); call.specularColor = glm::vec3(0.0f); call.emissive = glm::vec3(0.0f); call.opacity = 1.0f; call.additiveBlend = true; call.transparent = true;
            } else if (call.shaderMode == ShaderMode::UnlitTexture || call.shaderMode == ShaderMode::LightmapOnly || call.shaderMode == ShaderMode::UnlitAdd) {
                call.specularColor = glm::vec3(0.0f); call.emissive = glm::vec3(0.0f); call.opacity = 1.0f;
                if (call.shaderMode == ShaderMode::UnlitAdd) { call.baseColor = paramVec(d.params, "cBase", glm::vec3(0.3f), time); call.additiveBlend = true; call.transparent = true; }
                else call.baseColor = glm::vec3(1.0f);
                // Sky domes declare their only texture as tLightmap but sample it as the base color.
                if (call.shaderMode == ShaderMode::UnlitTexture && call.baseTexture == 0) call.baseTexture = call.lightmapTexture;
            }
            call.start = it.start;
            call.count = it.count;
            assignDrawLights(call, sceneCenter, sceneRadius);
            calls.push_back(call);
        }
    }

    // objects
    struct DbgRow { float maxExtent=0.0f; bool suspect=false; std::string text; };
    std::vector<DbgRow> dbgRows;
    if (std::getenv("SUSHI_DEBUG_DUMP")) { debugTransforms = true; if (debugDumpFrames <= 0) debugDumpFrames = 1; }
    bool dbgDump = debugTransforms && debugDumpFrames > 0;
    if (debugTransforms) {
        static int dbgFrame = 0;
        if (dbgDump || (dbgFrame++ % 120) == 0)
            std::fprintf(stderr, "[debug] t=%.3f instances=%zu sceneItems=%zu sceneDraws=%zu calls(before objects)=%zu dump=%d\n",
                         time, instances_.size(), sceneItems_.size(), scene_.draws.size(), calls.size(), dbgDump ? 1 : 0);
    }
    if (dbgDump) {
        for (size_t si = 0; si < sceneItems_.size(); ++si) {
            const SceneItem& it = sceneItems_[si];
            if (it.draw >= scene_.draws.size()) continue;
            const Draw& d = scene_.draws[it.draw];
            size_t gi = d.geometry();
            std::string shader;
            if (gi < scene_.geometry.size()) {
                size_t shi = scene_.geometry[gi].shader();
                if (shi < sceneFile_.shaders.size()) shader = sceneFile_.shaders[shi].raw.empty() ? "" : Reader::cstr(sceneFile_.shaders[shi].raw.data(), sceneFile_.shaders[shi].raw.size());
            }
            DbgRow row;
            row.text = "[dbg scene] item=" + std::to_string(si) + " draw=" + std::to_string(it.draw) + " geom=" + std::to_string(gi)
                + " start=" + std::to_string(it.start) + " count=" + std::to_string(it.count)
                + " shader=" + shader;
            // try bounds
            if (gi < scene_.geometry.size()) {
                const Chunk& chunk = scene_.geometry[gi].chunk;
                size_t streamIdx = 0; size_t vbInStream = it.vb < chunk.streams.size() ? it.vb : 0; size_t ibSlot = 0;
                std::vector<gl::CanonicalVertex> verts; std::vector<uint32_t> idx;
                if (sceneChunkStreamToCanonical(chunk, streamIdx, vbInStream, ibSlot, verts, idx)) {
                    glm::vec3 bmin(1e30f), bmax(-1e30f);
                    for (auto& v: verts) { glm::vec3 p(v.pos[0],v.pos[1],v.pos[2]); bmin=glm::min(bmin,p); bmax=glm::max(bmax,p);} 
                    glm::vec3 ext=bmax-bmin; row.maxExtent = std::max(ext.x,std::max(ext.y,ext.z));
                    char buf[256]; std::snprintf(buf,sizeof(buf)," verts=%zu ib=%zu bboxMin=(%.2f %.2f %.2f) bboxMax=(%.2f %.2f %.2f) extent=(%.2f %.2f %.2f)", verts.size(), idx.size(), bmin.x,bmin.y,bmin.z,bmax.x,bmax.y,bmax.z,ext.x,ext.y,ext.z);
                    row.text += buf;
                    if (row.maxExtent > 100000.0f || !std::isfinite(row.maxExtent)) row.suspect = true;
                }
            }
            dbgRows.push_back(std::move(row));
        }
    }
    for (size_t instIdx = 0; instIdx < instances_.size(); ++instIdx) {
        const Instance& inst = instances_[instIdx];
        if (!inst.normal) continue;
        float local = time - inst.start;
        if (time < inst.start || time >= inst.end) continue;
        if (!inst.clip.visible(local)) continue;
        if (inst.model >= models_.size()) continue;
        const Model& model = *models_[inst.model];

        std::vector<Place> pose = inst.clip.bones(local);
        std::vector<glm::mat4> bones(pose.size());
        for (size_t k = 0; k < pose.size(); ++k) { std::memcpy(&bones[k][0][0], pose[k].matrix, 16 * sizeof(float)); }
        if (bones.empty()) bones.push_back(identity);
        // Skinning matrices are the animation's bone matrices themselves:
        // original `SiComputeSkinningMatrix` reads `bones[slot].matrix` with no
        // inverse bind pose. Slots map to bones.
        std::vector<glm::mat4> skinning = bones;

        // which stream array
        for (size_t mi = 0; mi < model.meshes.size(); ++mi) {
            const Mesh& mesh = model.meshes[mi];
            uint32_t mflags = mesh.flags();
            bool transparent = (mflags & 8u) != 0;
            bool hidden = (mflags & 0x10u) != 0;
            if (hidden) continue;
            // Some Sushi meshes carry per-vertex blend indices with implicit weight 1
            // (no BlendWeight element), e.g. ToyShop lamp flares; treat as skinned.
            bool skinned = (mesh.header.element("blendweight", 0) != nullptr || mesh.header.element("blendindices", 0) != nullptr) && !bones.empty();

            const std::vector<SubDraw>* subdraws = mi < model.subdraws.size() ? &model.subdraws[mi] : nullptr;
            std::vector<SubDraw> scanned;
            if (!subdraws || subdraws->empty()) { scanned = scanMeshDraws(mesh); subdraws = &scanned; }

            for (const SubDraw& sub : *subdraws) {
                if (sub.count == 0) continue;
                uint32_t startOut = sub.start, countOut = sub.count;
                // We render with range from commands; mesh built with correct ib; start/count refer into it.
                int shapeFrame = 0;
                if (mesh.frames.size() > 1) {
                    shapeFrame = int(morphShapeFrame(mesh, local).first);
                    // Original stream arrays may start at a fixed frame offset.
                    size_t saIdx = 0;
                    if (!mesh.streamMaps.empty() && !mesh.streamMaps[0].empty() && mesh.streamMaps[0][0] < mesh.streamArrays.size())
                        saIdx = mesh.streamMaps[0][0];
                    if (saIdx < mesh.streamArrays.size()) {
                        int32_t streamFrame = int32_t(mesh.streamArrays[saIdx].frame);
                        if (streamFrame >= 0) shapeFrame += streamFrame;
                    }
                }
                gl::Mesh* gmesh = model.morph
                    ? objSubdrawMorphMesh(mesh, sub, local, morphScratch_, startOut, countOut)
                    : objSubdrawMesh(inst.model, mi, sub, startOut, countOut, shapeFrame);
                if (!gmesh) continue;

                // palette
                std::vector<glm::mat4> palette(size_t(maxBones), identity);
                size_t nb = skinning.size();
                for (int slot = 0; slot < maxBones; ++slot) {
                    int bi = sub.slots[slot];
                    if (bi < 0) bi = 0;
                    if (nb > 0) {
                        size_t bone = (size_t(bi) < nb) ? size_t(bi) : 0u; // avoid modulo remap to unrelated bone
                        palette[size_t(slot)] = skinning[bone];
                    }
                }

                // base texture
                GLuint baseTex = 0;
                if (sub.baseTexIndex >= 0 && size_t(sub.baseTexIndex) < model.textures.size()) baseTex = model.textures[size_t(sub.baseTexIndex)];
                // If op2 did not map a slot, fall back only when the object's
                // texture list lines up 1:1 with the shader's declared slots.
                const bool slotAligned = model.textures.size() == mesh.header.textures.size();
                auto slotTexture = [&](int slot) -> GLuint {
                    if (!slotAligned || slot < 0 || size_t(slot) >= model.textures.size()) return 0;
                    return model.textures[size_t(slot)];
                };
                if (baseTex == 0) baseTex = slotTexture(findBaseSlot(mesh.header));

                DrawCall call;
                call.mesh = gmesh;
                // Skinned meshes use bone palette matrices directly (world-space skinning).
                // Non-skinned meshes are transformed by the bound bone/root matrix.
                call.model = identity;
                if (!skinned) {
                    int bi = sub.slots[0];
                    if (bi < 0) bi = 0;
                    if (nb > 0) {
                        size_t bone = (size_t(bi) < nb) ? size_t(bi) : 0u;
                        call.model = skinning[bone];
                    }
                }
                call.palette = std::move(palette);
                call.skinned = skinned;
                call.transparent = transparent;
                call.baseTexture = baseTex;
                const shaders::ShaderClassification classification = shaders::classifyShader(mesh.shader);
                ShaderMode shaderMode = classification.mode;
                call.shaderMode = shaderMode;
                call.reflectionOnly = shaders::isReflectionOnlyShader(mesh.shader);
                bool fullBright = classification.fullBright;
                call.fullBright = fullBright;
                if (dynamicShaders && dynamicArc_) {
                    ShaderHints h = dynamicShaderHints(*dynamicArc_, mesh.shader);
                    if (h.loaded) {
                        if (h.trans) call.transparent = true;
                        if (h.additive) { call.additiveBlend = true; call.transparent = true; }
                    }
                }
                if (dynamicArc_ && (applyAllPassStates_ || shaders::usesMaterialHints(shaderMode))) {
                    ShaderHints mh = materialHints(*dynamicArc_, mesh.shader);
                    if (mh.loaded) {
                        if (mh.alphaTest) { call.alphaTest = true; call.alphaRef = mh.alphaRef; }
                        if (mh.wireframe) call.wireframe = true;
                        if (mh.blend) {
                            call.transparent = true;
                            call.blendEnabled = true;
                            call.blendSrc = blendFactorToGl(mh.blendSrc);
                            call.blendDst = blendFactorToGl(mh.blendDst);
                        }
                        if (mh.additive) { call.additiveBlend = true; call.transparent = true; }
                        if (mh.noZWrite) call.noZWrite = true;
                        if (!mh.depthTest) call.depthTest = false;
                    }
                }
                {
                    const shaders::ShaderNameFlags flags = shaders::shaderNameFlags(mesh.shader);
                    if (flags.transparent) call.transparent = true;
                    if (flags.additive) { call.transparent = true; call.additiveBlend = true; }
                }
                call.baseColor = glm::vec3(1.0f);
                call.specularColor = glm::vec3(1.0f);
                // per-draw `Edited` + mesh shader params
                call.baseColor = meshEditedVec(mesh, sub.params, {"cBaseColor", "cDiffuseColor", "cDiffuse", "cColor", "cBase", "cTint", "vColor", "vBaseColor"}, glm::vec3(1.0f), local);
                call.specularColor = meshEditedVec(mesh, sub.params, {"cSpecularColor", "cSpecular", "cSpecColor"}, glm::vec3(1.0f), local);
                call.emissive = meshEditedVec(mesh, sub.params, {"cEmissiveColor", "cEmissive", "cSelfIllum", "cGlowColor", "cGlow"}, glm::vec3(0.0f), local);
                call.shininess = meshEditedFloat(mesh, sub.params, {"fShininess", "fSpecularPower", "specularPower", "fSpecularExponent", "fShininess", "fSpecPower", "fSpecular", "fShininess", "fSpecularShininess"}, 32.0f, local);
                // common multipliers
                call.shininess *= meshEditedFloat(mesh, sub.params, {"fSpecularScale"}, 1.0f, local);
                if (call.shininess < 1.0f) call.shininess = 32.0f;
                call.specularColor *= meshEditedFloat(mesh, sub.params, {"fSpecularScale"}, 1.0f, local);
                call.emissive += call.baseColor * meshEditedFloat(mesh, sub.params, {"fGlowStrength", "fGlowAmountEmissive", "fBrightness", "fDiffuseBrightness"}, 0.0f, local);   // conservative glow adds
                call.opacity = meshEditedFloat(mesh, sub.params, {"fOpacity", "fAlpha", "fTransparency", "fAlphaScale"}, 1.0f, local);
                call.bumpScale = meshEditedFloat(mesh, sub.params, {"fBumpScale", "vBumpScale", "bumpScale", "fNormalScale", "fNormalDepth", "fBumpDepth", "fBumpAmount", "fBumpStrength"}, 1.0f, local);
                call.bumpXyScale = classification.bumpXyScale;
                // lightmap + bump
                call.lightmapTexture = sub.lightTexIndex >= 0 && size_t(sub.lightTexIndex) < model.textures.size()
                    ? model.textures[size_t(sub.lightTexIndex)] : slotTexture(findLightmapSlot(mesh.header));
                call.bumpTexture = sub.bumpTexIndex >= 0 && size_t(sub.bumpTexIndex) < model.textures.size()
                    ? model.textures[size_t(sub.bumpTexIndex)] : slotTexture(findBumpSlot(mesh.header));
                call.cubeTexture = sub.cubeTexIndex >= 0 && size_t(sub.cubeTexIndex) < model.textures.size()
                    ? model.textures[size_t(sub.cubeTexIndex)] : slotTexture(findCubeSlot(mesh.header));
                call.glossTexture = sub.glossTexIndex >= 0 && size_t(sub.glossTexIndex) < model.textures.size()
                    ? model.textures[size_t(sub.glossTexIndex)] : slotTexture(findSlotNames(mesh.header, {"tSpec", "tSpecular", "tGloss"}));
                call.puddleTexture = sub.puddleTexIndex >= 0 && size_t(sub.puddleTexIndex) < model.textures.size()
                    ? model.textures[size_t(sub.puddleTexIndex)] : slotTexture(findSlotNames(mesh.header, {"tPuddleMap", "tPuddleMask"}));
                // Shader-specific exact backports. Don't leak parameters the
                // original shader doesn't read into its output.
                if (shaderMode == ShaderMode::SolidColor) {
                    call.baseColor = meshEditedVec(mesh, sub.params, {"vColor"}, glm::vec3(0.8f), local);
                    call.specularColor = glm::vec3(0.0f);
                    call.emissive = glm::vec3(0.0f);
                    call.opacity = 1.0f;
                    call.bumpScale = 1.0f;
                } else if (shaderMode == ShaderMode::WireFrame) {
                    call.wireframe = true;
                    call.baseColor = meshEditedVec(mesh, sub.params, {"vColor"}, glm::vec3(1.0f), local);
                    call.specularColor = glm::vec3(0.0f);
                    call.emissive = glm::vec3(0.0f);
                    call.opacity = 1.0f;
                } else if (shaderMode == ShaderMode::ToyShopBase || shaderMode == ShaderMode::ToyShopPuddles
                           || shaderMode == ShaderMode::ToyShopSidewalk) {
                    call.baseColor = glm::vec3(1.0f);
                    call.emissive = glm::vec3(0.0f);
                    call.opacity = meshEditedFloat(mesh, sub.params, {"fGlowAmount"}, 0.0f, local);
                } else if (shaderMode == ShaderMode::LampFlare || shaderMode == ShaderMode::LampFlareStreet) {
                    float def = shaderMode == ShaderMode::LampFlare ? 1.0f : 0.7f;
                    call.baseColor = meshEditedVec(mesh, sub.params, {"vColor"}, glm::vec3(def, def * 0.9f, def * 0.7f), local);
                    call.baseColor *= meshEditedFloat(mesh, sub.params, {"fBrightness"}, 1.0f, local);
                    call.specularColor = glm::vec3(0.0f);
                    call.emissive = glm::vec3(0.0f);
                    call.opacity = 1.0f;
                    call.additiveBlend = true;
                } else if (shaderMode == ShaderMode::LampBulb) {
                    glm::vec4 bulb = meshEditedVec4(mesh, sub.params, {"cBaseColor"}, glm::vec4(1.0f, 0.8f, 0.4f, 1.0f), local);
                    call.baseColor = glm::vec3(bulb);
                    call.opacity = bulb.a;
                    call.specularColor = glm::vec3(0.0f);
                    call.emissive = glm::vec3(0.0f);
                } else if (fullBright) {
                    // original FullBright shaders read base texture + `fGlowAmount`,
                    // not generic diffuse/specular/emissive/base-color parameters.
                    call.baseColor = glm::vec3(1.0f);
                    call.specularColor = glm::vec3(0.0f);
                    call.emissive = glm::vec3(0.0f);
                    float glowDefault = shaderMode == ShaderMode::GasSignFullBright ? 1.0f : 0.0f;   // original FullBright fGlowAmount defaults
                    call.opacity = meshEditedFloat(mesh, sub.params, {"fGlowAmount"}, glowDefault, local);
                    call.bumpScale = 1.0f;
                } else if (shaderMode == ShaderMode::FloorReflection || shaderMode == ShaderMode::TableReflection) {
                    call.specularColor = glm::vec3(0.0f); call.emissive = glm::vec3(0.0f); call.opacity = 1.0f;
                    call.reflectionStrength = meshEditedFloat(mesh, sub.params, {"BumpStrength", "fBumpStrength"}, shaderMode == ShaderMode::FloorReflection ? 0.1f : 0.05f, local);
                    if (shaderMode == ShaderMode::TableReflection)
                        call.reflectionTint = meshEditedVec(mesh, sub.params, {"cGlow"}, glm::vec3(0.4f), local);
                } else if (shaderMode == ShaderMode::LightCone || shaderMode == ShaderMode::LightConeAngled) {
                    call.baseColor = glm::vec3(1.0f);
                    call.specularColor = glm::vec3(0.0f);
                    call.emissive = glm::vec3(0.0f);
                    call.opacity = 1.0f;
                    call.additiveBlend = true;
                    call.transparent = true;
                } else if (shaderMode == ShaderMode::EnvGlass) {
                    call.specularColor = glm::vec3(0.0f);
                    call.emissive = glm::vec3(0.0f);
                    call.transparent = true;
                } else if (shaderMode == ShaderMode::UnlitTexture || shaderMode == ShaderMode::LightmapOnly || shaderMode == ShaderMode::UnlitAdd) {
                    call.baseColor = shaderMode == ShaderMode::UnlitAdd ? call.baseColor : glm::vec3(1.0f);
                    call.specularColor = glm::vec3(0.0f);
                    call.emissive = glm::vec3(0.0f);
                    call.opacity = 1.0f;
                    if (shaderMode == ShaderMode::UnlitAdd) {
                        call.baseColor = meshEditedVec(mesh, sub.params, {"cBase", "vColor", "cColor"}, glm::vec3(0.3f), local);
                        call.additiveBlend = true;
                        call.transparent = true;
                    }
                    // Sky domes declare their only texture as tLightmap but sample it as the base color.
                    if (shaderMode == ShaderMode::UnlitTexture && call.baseTexture == 0) call.baseTexture = call.lightmapTexture;
                }
                call.start = startOut;
                call.count = countOut;
                // Skip degenerate/collapsed transforms (hidden-by-scale matrices) to avoid spike/zero-extent artifacts.
                if (!call.skinned) {
                    if (debugMatCollapsed(call.model)) continue;
                } else if (!skinning.empty()) {
                    bool anyLive = false;
                    for (int slot = 0; slot < 8; ++slot) {
                        int bi = sub.slots[slot]; if (bi < 0) bi = 0;
                        size_t bone = (size_t(bi) < skinning.size()) ? size_t(bi) : 0u;
                        if (!debugMatCollapsed(skinning[bone])) { anyLive = true; break; }
                    }
                    if (!anyLive) continue;
                }
                if (dbgDump) {
                    DbgRow row;
                    row.text = "[dbg obj] inst=" + std::to_string(instIdx) + " name=" + inst.name
                        + " model=" + std::to_string(inst.model) + " mesh=" + std::to_string(mi)
                        + " shader=" + mesh.shader
                        + " skinned=" + (call.skinned ? "1" : "0")
                        + " start=" + std::to_string(startOut) + " count=" + std::to_string(countOut)
                        + " vb=" + std::to_string(sub.vbGlobal) + " ib=" + std::to_string(sub.ibSlot) + " vbSlot=" + std::to_string(sub.vbSlot);
                    char slotBuf[256]; std::snprintf(slotBuf,sizeof(slotBuf)," slots0-7=[%d,%d,%d,%d,%d,%d,%d,%d]", sub.slots[0],sub.slots[1],sub.slots[2],sub.slots[3],sub.slots[4],sub.slots[5],sub.slots[6],sub.slots[7]);
                    row.text += slotBuf;
                    glm::vec3 bmin(0), bmax(0); size_t vcount=0;
                    size_t frame = shapeFrame;
                    if (frame >= (mesh.frames.empty()?0:mesh.frames.size())) frame = 0;
                    if (debugLocalBounds(mesh, size_t(std::max(0, sub.vbGlobal)), frame, bmin, bmax, vcount)) {
                        glm::vec3 ext = bmax - bmin;
                        float localMax = std::max(ext.x,std::max(ext.y,ext.z));
                        glm::vec3 worldExt = ext;
                        if (call.skinned) {
                            // conservative: union bbox transformed by first 8 mapped bones
                            bool any = false;
                            for (int slot = 0; slot < 8; ++slot) {
                                int bi = sub.slots[slot]; if (bi < 0) bi = 0;
                                if (skinning.empty()) continue;
                                const glm::mat4& bm = skinning[size_t(bi % int(skinning.size()))];
                                glm::vec3 e2 = debugXformExtent(bm, bmin, bmax);
                                if (!any) { worldExt = e2; any = true; }
                                else worldExt = glm::max(worldExt, e2);
                                if (debugMatBad(bm)) row.suspect = true;
                            }
                        } else {
                            worldExt = debugXformExtent(call.model, bmin, bmax);
                            if (debugMatBad(call.model)) row.suspect = true;
                        }
                        row.maxExtent = std::max(worldExt.x,std::max(worldExt.y,worldExt.z));
                        char buf[512];
                        std::snprintf(buf,sizeof(buf)," verts=%zu localMin=(%.2f %.2f %.2f) localMax=(%.2f %.2f %.2f) localExtent=(%.2f %.2f %.2f) worldExtent~=(%.2f %.2f %.2f) maxExtent=%.2f",
                                      vcount,bmin.x,bmin.y,bmin.z,bmax.x,bmax.y,bmax.z,ext.x,ext.y,ext.z,worldExt.x,worldExt.y,worldExt.z,row.maxExtent);
                        row.text += buf;
                        if (row.maxExtent > 100000.0f || !std::isfinite(row.maxExtent) || localMax > 100000.0f) row.suspect = true;
                    } else {
                        row.text += " bounds=unavailable";
                    }
                    // bone index / palette sanity
                    if (call.skinned) {
                        int maxSlotBone = 0;
                        for (int slot=0; slot<maxBones; ++slot) maxSlotBone = std::max(maxSlotBone, sub.slots[slot]);
                        char bbuf[128]; std::snprintf(bbuf,sizeof(bbuf)," bones=%zu maxSlotBone=%d", skinning.size(), maxSlotBone);
                        row.text += bbuf;
                        if (skinning.empty() || (maxSlotBone >= int(skinning.size()) && !skinning.empty())) row.suspect = true;
                    } else {
                        char bbuf[128]; std::snprintf(bbuf,sizeof(bbuf)," modelMaxAbs=%.3f", debugMatMaxAbs(call.model));
                        row.text += bbuf;
                    }
                    dbgRows.push_back(std::move(row));
                }
                glm::vec3 drawCenter = model.center;
                if (call.skinned && !call.palette.empty()) drawCenter = glm::vec3(call.palette[0] * glm::vec4(model.center, 1.0f));
                else if (!call.skinned) drawCenter = glm::vec3(call.model * glm::vec4(model.center, 1.0f));
                assignDrawLights(call, drawCenter, model.radius);
                calls.push_back(call);
            }
        }
    }

    if (dbgDump) {
        std::sort(dbgRows.begin(), dbgRows.end(), [](const DbgRow& a, const DbgRow& b) {
            if (a.suspect != b.suspect) return a.suspect > b.suspect;
            return a.maxExtent > b.maxExtent;
        });
        std::fprintf(stderr, "[debug] ===== DRAW SNAPSHOT (%zu rows) =====\n", dbgRows.size());
        size_t shown = 0;
        for (const auto& r : dbgRows) {
            std::fprintf(stderr, "%s%s\n", r.suspect ? "[SUSPECT] " : "", r.text.c_str());
            if (++shown >= 200) { std::fprintf(stderr, "[debug] ... truncated (%zu more rows)\n", dbgRows.size() - shown); break; }
        }
        std::fprintf(stderr, "[debug] ===== END SNAPSHOT =====\n");
        if (debugDumpFrames > 0) debugDumpFrames--;
    }

    calls.insert(calls.end(), extraCalls.begin(), extraCalls.end());

    // sort transparent last
    std::stable_sort(calls.begin(), calls.end(), [](const DrawCall& a, const DrawCall& b) { return !a.transparent && b.transparent; });

    // Drive the script once per frame: it updates shaderParam and builds the
    // pass/FBO command list for this frame.
    if (sdsRuntime_) {
        sdsRuntime_->beginFrame();
        sdsRuntime_->setWorldTime(time);
        sdsRuntime_->setViewMatrix(camera.view());
        sdsRuntime_->setCameraPosition(camera.position);
        if (sdsRuntime_->hasFunction("DrawNormal")) {
            std::string scriptErr;
            if (!sdsRuntime_->call("DrawNormal", {"false", "false", "false", "false"}, scriptErr))
                std::fprintf(stderr, "[sds] %s\n", scriptErr.c_str());
        }
    }

    // lighting
    glm::vec3 lDir, lColor, lAmbient;
    sceneLighting(time, lDir, lColor, lAmbient);
    renderTime_ = time;

    // shadow
    glm::mat4 shadowMatrix(1.0f);
    bool shadowsOn = shadows && shadowFbo_ && shadowFbo_->valid();
    // we can't call ensureFbo inside const; it's non-const member; fine.
    const_cast<SushiEngine*>(this)->ensureFbo(width, height);
    shadowsOn = shadows && shadowFbo_ && shadowFbo_->valid();

    if (shadowsOn) {
        glm::vec3 lpos(0.0f), ldir(0, -1, 0);
        float range = sceneRadius;
        pickShadowLight(time, lpos, ldir, range);
        if (glm::length(ldir) < 1e-6f) ldir = lightDir;
        ldir = glm::normalize(ldir);
        // light view-proj
        glm::vec3 center = sceneCenter;
        // aim at scene center; simplified
        float dist = range > 1.0f ? range * 0.5f : sceneRadius;
        glm::vec3 lpos2 = lpos;
        // If light is a directional fallback, position it back along -dir.
        // lpos from scene spotlights points at their own location; aim at center anyway.
        glm::vec3 up(0.0f, 1.0f, 0.0f);
        if (std::fabs(glm::dot(ldir, up)) > 0.99f) up = glm::vec3(0.0f, 0.0f, 1.0f);
        // We need light position; scene spotlights have position. pickShadowLight fills pos.
        glm::vec3 aimCenter = center;
        glm::vec3 eye = lpos2;
        // If eye coincides with aim, push back.
        if (glm::length(eye - aimCenter) < 1e-3f) eye = aimCenter - ldir * dist;
        // Aim along light direction instead of center when we have explicit direction.
        // Use eye + ldir * something toward center projection; simplified aim at center.
        glm::mat4 lightView = glm::lookAt(eye, aimCenter, up);
        float farP = std::max(10.0f, range);
        float nearP = 1.0f;
        // perspective ~90deg
        glm::mat4 lightProjWgpu;
        {
            float s = 1.0f;
            float depth = farP - nearP;
            lightProjWgpu = glm::mat4(0.0f);
            lightProjWgpu[0][0] = s; lightProjWgpu[1][1] = s;
            lightProjWgpu[2][2] = -farP / depth; lightProjWgpu[2][3] = -1.0f; lightProjWgpu[3][2] = -nearP * farP / depth;
        }
        glm::mat4 lightProj = Lens::toOpenGL(lightProjWgpu);
        glm::mat4 lightViewProj = lightProj * lightView;
        shadowMatrix = lightViewProj;   // world->shadow NDC; shader maps to [0,1]
        // shadow calls: only opaque casters
        std::vector<DrawCall> shadowCalls;
        for (const DrawCall& c : calls)
            if (c.castsShadow && !c.transparent && !c.reflectionOnly) shadowCalls.push_back(c);
        renderShadowPass(shadowCalls, lightViewProj);
    }

    // Planar reflection pass for the floor mirror (`DrawReflections("RefObj", 1)`).
    // The original script redirects `cReflection`; here one reflection target is
    // rendered per frame and sampled by the reflection shaders.
    renderWidth_ = width; renderHeight_ = height;
    GLuint reflectionTex = 0;
    if (reflectionFbo_ && reflectionFbo_->valid() && sceneLoaded_ && !sceneFile_.mirrors.empty()) {
        const Mirror* chosen = nullptr;
        for (const Mirror& m : sceneFile_.mirrors)
            if (!m.raw.empty() && Reader::u32_at(m.raw.data(), 0) == 1) { chosen = &m; break; }
        if (!chosen) chosen = &sceneFile_.mirrors.front();
        if (chosen->raw.size() >= 0x1e8) {
            glm::mat4 mirrorMatrix;
            std::memcpy(&mirrorMatrix[0][0], chosen->raw.data() + 0x1d8, 16 * sizeof(float));
            glm::mat4 mirrorView = view * mirrorMatrix;
            glm::vec3 mirrorCam = glm::vec3(glm::inverse(mirrorView)[3]);
            std::vector<DrawCall> reflectionCalls;
            reflectionCalls.reserve(calls.size());
            for (const DrawCall& c : calls)
                if (c.shaderMode != ShaderMode::FloorReflection && c.shaderMode != ShaderMode::TableReflection)
                    reflectionCalls.push_back(c);
            reflectionFbo_->bind();
            glViewport(0, 0, 512, 384);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClearDepth(1.0);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LEQUAL);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glDisable(GL_SCISSOR_TEST);
            glm::mat4 mirrorViewProj = projection * mirrorView;
            renderCalls(reflectionCalls, false, mirrorViewProj, shadowMatrix, mirrorCam, lDir, lColor, lAmbient,
                        shadowFbo_ ? shadowFbo_->colorTexture() : 0, shadowsOn, false);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            renderCalls(reflectionCalls, false, mirrorViewProj, shadowMatrix, mirrorCam, lDir, lColor, lAmbient,
                        shadowFbo_ ? shadowFbo_->colorTexture() : 0, shadowsOn, true);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            reflectionFbo_->unbind();
            reflectionTex = reflectionFbo_->colorTexture();
        }
    }
    if (reflectionTex) for (DrawCall& c : calls) c.reflectionTexture = reflectionTex;

    // render scene
    bool useFbo = postProcess && sceneFbo_ && sceneFbo_->valid();
    GLuint targetColorTex = 0;
    if (useFbo) sceneFbo_->bind(); else { if (gl::pfnBindFramebuffer) gl::pfnBindFramebuffer(GL_FRAMEBUFFER, 0); }
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);   // simplified; winding per source varies
    glFrontFace(GL_CW);   // D3D9 clockwise front faces
    glCullFace(GL_BACK);
    glDisable(GL_SCISSOR_TEST);
    if (wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

    // opaque
    renderCalls(calls, false, viewProj, shadowMatrix, camPos, lDir, lColor, lAmbient, shadowFbo_ ? shadowFbo_->colorTexture() : 0,
                shadowsOn, false);
    // transparent
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    renderCalls(calls, false, viewProj, shadowMatrix, camPos, lDir, lColor, lAmbient, shadowFbo_ ? shadowFbo_->colorTexture() : 0,
                shadowsOn, true);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // particles draw after opaque + transparent geometry, into the same target
    renderParticles(time, view, projection);

    if (wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    if (useFbo) {
        targetColorTex = sceneFbo_->colorTexture();
        sceneFbo_->unbind();

        const bool useGlowParams = applyAllPassStates_ && sdsRuntime_ != nullptr;
        glm::vec4 extractTone(0.0f, 4.0f, 1.0f, 0.5f);
        glm::vec4 sceneTone(0.0f, 1.0f, 4.0f, 0.0f);
        glm::vec4 glowTone(0.0f, 1.0f, 6.0f, 0.0f);
        float extractPower = 0.98f, glowScale = 0.7f, glowJuice = 0.28f, glowAlpha = 1.0f;
        if (useGlowParams) {
            const sds::ScriptParams& sp = sdsRuntime_->params();
            extractTone = sp.vec4("GlowExtractToneMap", extractTone);
            sceneTone = sp.vec4("NoGlowToneMap", sceneTone);
            glowTone = sp.vec4("GlowAddToneMap", glowTone);
            extractPower = sp.number("AllGlowExtractPower", extractPower);
            glowScale = sp.number("AllGlowScale", glowScale);
            glowJuice = sp.number("AllGlowJuice", glowJuice);
            glowAlpha = sp.number("AllGlowAlpha", glowAlpha);
        }

        // Without script glow parameters keep the standalone brightness pass.
        if (sdsRuntime_ && postFbo_ && postFbo_->valid() && !useGlowParams) {
            const glm::vec4 tone = sdsRuntime_->params().vec4("NoGlowToneMap", glm::vec4(0.0f, 1.0f, 1.0f, 0.0f));
            if (tone.z != 1.0f || tone.x != 0.0f || tone.y != 1.0f || tone.w != 0.0f) {
                postFbo_->bind();
                glViewport(0, 0, int(postFbo_->width()), int(postFbo_->height()));
                glDisable(GL_DEPTH_TEST);
                glDisable(GL_BLEND);
                brightnessProgram_.use();
                brightnessProgram_.set4f("u_tone_map", tone.x, tone.y, tone.z, tone.w);
                brightnessProgram_.set1f("u_glow_alpha", 1.0f);
                renderFullscreen(targetColorTex, brightnessProgram_, "u_image");
                postFbo_->unbind();
                targetColorTex = postFbo_->colorTexture();
            }
        }

        bool glow = bloomFboA_ && bloomFboA_->valid() && bloomFboB_ && bloomFboB_->valid();
        if (glow) {
            int bw = int(bloomFboA_->width()), bh = int(bloomFboA_->height());
            // Bright/glow extraction from the pre-rescale scene, matching the
            // original order (ScaleBrightness happens at composite time).
            bloomFboA_->bind();
            glViewport(0, 0, bw, bh);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);
            bloomBrightProgram_.use();
            bloomBrightProgram_.set1i("u_use_glow_params", useGlowParams ? 1 : 0);
            bloomBrightProgram_.set4f("u_extract_tone", extractTone.x, extractTone.y, extractTone.z, extractTone.w);
            bloomBrightProgram_.set1f("u_extract_power", extractPower);
            bloomBrightProgram_.set1f("u_glow_alpha", glowAlpha);
            // Knee derived from the script exposure: 0.5 and 1.5 scene units.
            bloomBrightProgram_.set1f("u_bloom_knee", 0.5f / std::max(sceneTone.z, 1.0f));
            bloomBrightProgram_.set1f("u_bloom_white", 1.5f / std::max(sceneTone.z, 1.0f));
            renderFullscreen(targetColorTex, bloomBrightProgram_, "u_image");
            // horizontal blur
            bloomFboB_->bind();
            glViewport(0, 0, bw, bh);
            bloomBlurProgram_.use();
            bloomBlurProgram_.set2f("u_texel", 1.0f / float(bw), 0.0f);
            renderFullscreen(bloomFboA_->colorTexture(), bloomBlurProgram_, "u_image");
            // vertical blur
            bloomFboA_->bind();
            glViewport(0, 0, bw, bh);
            bloomBlurProgram_.use();
            bloomBlurProgram_.set2f("u_texel", 0.0f, 1.0f / float(bh));
            renderFullscreen(bloomFboB_->colorTexture(), bloomBlurProgram_, "u_image");
        }
        if (gl::pfnBindFramebuffer) gl::pfnBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        if (glow) {
            bloomCompositeProgram_.use();
            bloomCompositeProgram_.set1f("u_strength", 1.5f);
            bloomCompositeProgram_.set1i("u_use_glow_params", useGlowParams ? 1 : 0);
            bloomCompositeProgram_.set4f("u_scene_tone", sceneTone.x, sceneTone.y, sceneTone.z, sceneTone.w);
            bloomCompositeProgram_.set4f("u_glow_tone", glowTone.x, glowTone.y, glowTone.z, glowTone.w);
            bloomCompositeProgram_.set1f("u_glow_scale", glowScale);
            bloomCompositeProgram_.set1f("u_glow_juice", glowJuice);
            renderFullscreen(targetColorTex, bloomCompositeProgram_, "u_scene", bloomFboA_->colorTexture(), "u_bloom");
        } else {
            renderFullscreen(targetColorTex, presentProgram_, "u_image");
        }
    }
}

void SushiEngine::renderLogoOverlay(GLuint texture, float logoAspect, int width, int height, float widthFrac, float alpha) {
    if (!texture || width <= 0 || height <= 0 || alpha <= 0.0f) return;
    float aspect = float(width) / float(height);
    if (logoAspect <= 0.0f) logoAspect = 1.0f;
    float x1 = 0.94f;
    float x0 = x1 - widthFrac * 2.0f;   // widthFrac = fraction of screen width
    float y0 = -0.94f;
    float y1 = y0 + (x1 - x0) * aspect / logoAspect;
    // clip-space quad + uv + color
    float r=1,g=1,b=1,a=alpha;
    float verts[6 * 8] = {
        x0,y0, 0,0, r,g,b,a,   x1,y0, 1,0, r,g,b,a,   x1,y1, 1,1, r,g,b,a,
        x0,y0, 0,0, r,g,b,a,   x1,y1, 1,1, r,g,b,a,   x0,y1, 0,1, r,g,b,a,
    };
    GLuint vbo = 0;
    if (!gl::pfnGenBuffers) return;
    gl::pfnGenBuffers(1, &vbo);
    gl::pfnBindBuffer(GL_ARRAY_BUFFER, vbo);
    gl::pfnBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STREAM_DRAW);
    overlayProgram_.use();
    if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    overlayProgram_.set1i("u_image", 0);
    // overlay shader reads a_pos/a_uv/a_color; we must emit a_color too.
    // shader translated uses a_color; we bind it.
    gl::pfnVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(0));
    gl::pfnEnableVertexAttribArray(0);
    gl::pfnVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(8));
    gl::pfnEnableVertexAttribArray(1);
    // Overlay shader in shaders/common/fullscreen.cpp uses a_pos/a_uv + a_color; a_color bound to 2 in Program::build.
    gl::pfnVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(16));
    gl::pfnEnableVertexAttribArray(2);
    for (int i = 3; i < 10; ++i) gl::pfnDisableVertexAttribArray(i);
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisable(GL_BLEND);
    for (int i = 0; i < 3; ++i) gl::pfnDisableVertexAttribArray(i);
    gl::pfnBindBuffer(GL_ARRAY_BUFFER, 0);
    if (gl::pfnDeleteBuffers) gl::pfnDeleteBuffers(1, &vbo);
}

void SushiEngine::renderCube(const Camera& camera, float time, int width, int height, const glm::mat4& model, GLuint texture) {
    // Self-contained floating-cube rendering through the Sushi pipeline.
    // Builds a canonical cube mesh, renders it with `model`. Scene playback untouched.
    std::vector<gl::CanonicalVertex> verts;
    std::vector<uint32_t> indices;
    // makeCube lives in cube.hpp
    makeCube(verts, indices);
    gl::Mesh mesh;
    mesh.upload(verts, indices);
    DrawCall call;
    call.mesh = &mesh;
    call.model = model;
    call.baseTexture = texture;
    call.transparent = false;
    call.skinned = false;
    call.palette.assign(size_t(maxBones), glm::mat4(1.0f));
    call.baseColor = glm::vec3(1.0f);
    call.specularColor = glm::vec3(1.0f);
    call.shininess = 32.0f;
    call.opacity = 1.0f;
    call.start = 0;
    call.count = uint32_t(indices.size());
    render(camera, time, width, height, {call});
}

}  // namespace sushi
