#include "anim.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sushi {

namespace {

constexpr const char* kAnimSolMagic = "SOA RUN00 v00.02.01";

void matrix3(const float* r /*9 row-major*/, const float* t /*3*/, float out[16]) {
    // Matches sushi-formats matrix3(): transposes 3x3 into column-major, translation at m[12..14].
    out[0] = r[0]; out[1] = r[1]; out[2] = r[2]; out[3] = 0.0f;
    out[4] = r[3]; out[5] = r[4]; out[6] = r[5]; out[7] = 0.0f;
    out[8] = r[6]; out[9] = r[7]; out[10] = r[8]; out[11] = 0.0f;
    out[12] = t[0]; out[13] = t[1]; out[14] = t[2]; out[15] = 1.0f;
}

void quaternion(const float* q /*4*/, const float* t /*3*/, float out[16]) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float r[9] = {
        1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y + z * w), 2.0f * (x * z - y * w),
        2.0f * (x * y - z * w), 1.0f - 2.0f * (x * x + z * z), 2.0f * (y * z + x * w),
        2.0f * (x * z + y * w), 2.0f * (y * z - x * w), 1.0f - 2.0f * (x * x + y * y),
    };
    matrix3(r, t, out);
}

float f32at(const uint8_t* b, size_t o) { return Reader::f32_at(b, o); }

}  // namespace

float wrap(float time, float end) {
    float e = end > 1e-3f ? end : 1e-3f;
    float t = time > 0.0f ? time : 0.0f;
    float m = std::fmod(t, e);
    if (m < 0.0f) m += e;
    return m;
}

std::pair<size_t, float> locate(const float* gaps, size_t count, float time) {
    size_t i = 0;
    float start = 0.0f;
    size_t last = count > 2 ? count - 2 : 0;  // count.saturating_sub(2)
    if (count == 0) return {0, 0.0f};
    while (true) {
        float gap = gaps[i];
        if (i >= last || time < start + gap) {
            float f = gap > 0.0f ? (time - start) / gap : 0.0f;
            if (f < 0.0f) f = 0.0f;
            if (f > 1.0f) f = 1.0f;
            return {i, f};
        }
        start += gap;
        ++i;
    }
}

std::pair<size_t, float> locate(const std::vector<float>& gaps, float time) {
    return locate(gaps.data(), gaps.size(), time);
}

// --- Times ---
Times::Times(const std::vector<double>& gaps) {
    double t = 0.0;
    starts_.reserve(gaps.size());
    for (double g : gaps) {
        starts_.push_back(t);
        t += g;
    }
}

std::pair<size_t, float> Times::locate(float time) const {
    size_t n = starts_.size();
    if (n < 2) return {0, 0.0f};
    double t = double(time) + 1e-4;
    size_t i;
    // partition_point(|s| *s <= t).saturating_sub(1).min(n-2)
    size_t countLe = 0;
    for (size_t k = 0; k < n; ++k) {
        if (starts_[k] <= t) ++countLe; else break;  // starts sorted; non-decreasing
    }
    // starts can have duplicates; simple linear scan for correctness:
    countLe = size_t(std::upper_bound(starts_.begin(), starts_.end(), t) - starts_.begin());
    i = countLe == 0 ? 0 : countLe - 1;
    size_t maxi = n - 2;
    if (i > maxi) i = maxi;
    double gap = starts_[i + 1] - starts_[i];
    double f = gap > 1e-9 ? (t - 1e-4 - starts_[i]) / gap : 1.0;
    if (f < 0.0) f = 0.0;
    if (f > 1.0) f = 1.0;
    return {i, float(f)};
}

// --- Clip ---

Clip::Clip(const Animation& a) {
    duration_ = a.duration;
    bones_.reserve(a.bones.size());
    for (const Track& t : a.bones) {
        BoneRec b;
        b.times = Times(t.gaps);
        b.keys = t.keys;
        bones_.push_back(std::move(b));
    }
    // partition params
    for (const ParamTrack& p : a.params) {
        if (p.name == "SOLVisibility") {
            if (!hasVisibility_) { visibility_ = p; hasVisibility_ = true; }
        } else params_.push_back(p);
    }
    bounds_.reserve(a.bounds.size());
    for (const auto& b : a.bounds) {
        std::array<float, 10> rec{};
        for (size_t i = 0; i < 10 && i < b.size(); ++i) rec[i] = b[i];
        bounds_.push_back(rec);
    }
    boundTimes_ = Times(a.boundGaps);
    boundsEnd_ = a.maxTime;
}

std::vector<Place> Clip::bones(float time) const {
    float t = wrap(time);
    std::vector<Place> out;
    out.reserve(bones_.size());
    for (const BoneRec& b : bones_) {
        size_t n = b.keys.size();
        Place p;
        if (n == 0) { p.matrix[0]=p.matrix[5]=p.matrix[10]=p.matrix[15]=1.0f; out.push_back(p); continue; }
        auto [i, f] = b.times.locate(t);
        size_t j = i + 1 < n ? i + 1 : n - 1;
        const Key& ka = b.keys[i];
        const Key& kb = b.keys[j];
        for (int k = 0; k < 16; ++k) p.matrix[k] = ka.matrix[k] * (1.0f - f) + kb.matrix[k] * f;
        p.visible = ka.visible;  // original keeps covering key's value
        p.frame = ka.frame * (1.0f - f) + kb.frame * f;
        p.frames = ka.frames;
        out.push_back(p);
    }
    return out;
}

Place Clip::bone(size_t index, float time) const {
    Place p;
    for (int k = 0; k < 16; ++k) p.matrix[k] = 0.0f;
    p.matrix[0] = p.matrix[5] = p.matrix[10] = p.matrix[15] = 1.0f;
    if (index >= bones_.size()) return p;
    float t = wrap(time);
    const BoneRec& b = bones_[index];
    if (b.keys.empty()) return p;
    auto [i, f] = b.times.locate(t);
    size_t j = i + 1 < b.keys.size() ? i + 1 : b.keys.size() - 1;
    for (int k = 0; k < 16; ++k) p.matrix[k] = b.keys[i].matrix[k] * (1.0f - f) + b.keys[j].matrix[k] * f;
    p.visible = b.keys[i].visible;
    p.frame = b.keys[i].frame * (1.0f - f) + b.keys[j].frame * f;
    p.frames = b.keys[i].frames;
    return p;
}

static float trackTime(const ParamTrack& p, float time) { return wrap(time, Reader::f32_at(p.raw.data(), 0x4c)); }

bool Clip::visible(float time) const {
    if (!hasVisibility_) return true;
    const ParamTrack& v = visibility_;
    if (v.keys.size() <= 2) return true;
    // locate over key gaps k[0]; fraction into covering key
    std::vector<float> gaps;
    gaps.reserve(v.keys.size());
    for (const auto& k : v.keys) gaps.push_back(k[0]);
    float t = trackTime(v, time);
    auto [i, f] = locate(gaps, t);
    (void)f;
    size_t idx = i;
    uint32_t bits;
    float val = v.keys[idx][1];
    std::memcpy(&bits, &val, 4);
    return bits != 0;
}

std::vector<std::pair<std::string, std::array<float, 4>>> Clip::params(float time) const {
    std::vector<std::pair<std::string, std::array<float, 4>>> out;
    for (const ParamTrack& p : params_) {
        size_t n = p.keys.size();
        if (n == 0) continue;
        std::vector<float> gaps;
        gaps.reserve(n);
        for (const auto& k : p.keys) gaps.push_back(k[0]);
        float t = trackTime(p, time);
        auto [i, f] = locate(gaps, t);
        size_t j = i + 1 < n ? i + 1 : n - 1;
        const auto& a = p.keys[i];
        const auto& b = p.keys[j];
        std::array<float, 4> v{};
        if (p.kind == 1) {
            uint32_t bits;
            float val = a[1];
            std::memcpy(&bits, &val, 4);
            v[0] = float(bits); v[1] = v[2] = v[3] = 0.0f;
        } else {
            for (int k = 0; k < 4; ++k) v[k] = a[k + 1] * (1.0f - f) + b[k + 1] * f;
        }
        out.emplace_back(p.name, v);
    }
    return out;
}

bool Clip::bounds(float time, float outMin[3], float outMax[3], float outCenter[3], float& outRadius) const {
    if (bounds_.empty()) return false;
    size_t last = bounds_.size() - 1;
    float end = boundsEnd_ > 1e-3f ? boundsEnd_ : 1e-3f;
    (void)end;
    float t = ::sushi::wrap(time, boundsEnd_);  // Rust: wrap(time, self.bounds_end); wrap uses end.max(1e-3)
    auto [i0, f] = boundTimes_.locate(t);
    size_t i = i0 < last ? i0 : last;      // i.min(last)
    size_t j = i0 + 1 > last ? last : i0 + 1;  // (i+1).min(last)
    const auto& a = bounds_[i];
    const auto& b = bounds_[j];
    for (int k = 0; k < 3; ++k) {
        outMin[k] = a[k] * (1.0f - f) + b[k] * f;
        outMax[k] = a[3 + k] * (1.0f - f) + b[3 + k] * f;
        outCenter[k] = a[6 + k] * (1.0f - f) + b[6 + k] * f;
    }
    outRadius = a[9] + (b[9] - a[9]) * f;
    return true;
}

// --- reading ---

namespace {

Pose poseBase[] = {Pose::Matrix, Pose::Affine, Pose::FixedPosition, Pose::FixedRotation,
                   Pose::QuatPosition, Pose::QuatFixedPosition, Pose::Position5};
int widthBase[] = {16, 12, 9, 3, 7, 4, 5};
Track readTrack(Reader& r, bool long_, uint32_t maxKind) {
    size_t n = r.count();
    uint32_t kind = r.u32();
    r.u32();  // runtime pointer
    if (long_) r.skip(0x10);  // 30 and numbers of frames
    if (kind < 1 || kind > maxKind) throw Error("unknown bone track type " + std::to_string(kind));

    uint32_t family;
    uint32_t base;
    if (maxKind <= 6 && kind <= 6) {
        // pipedream v18 kinds are v21 family-0 kinds
        family = 0;
        base = kind - 1;
    } else if (kind <= 7) { family = 0; base = kind - 1; }
    else if (kind <= 13) { family = 1; base = kind - 8 + 1; }
    else if (kind <= 20) { family = 2; base = kind - 14; }
    else if (kind <= 26) { family = 3; base = kind - 21 + 1; }
    else if (kind <= 33) { family = 4; base = kind - 27; }
    else { family = 5; base = kind - 34 + 1; }

    Pose pose = poseBase[base];
    int width = widthBase[base];
    int skip = (family % 2 == 1) ? 2 : 1;
    int extra = (family / 2 == 0) ? 0 : (family / 2 == 1 ? 1 : 3);
    // Rust: extra = [0,1,3][(family/2)]; family/2 max 2
    {
        int e[3] = {0, 1, 3};
        extra = e[family / 2];
    }
    size_t stride = size_t(skip + width + extra) * 4;
    auto recs = r.records(n, stride);
    int lead = 0;
    if (pose == Pose::FixedPosition || pose == Pose::QuatFixedPosition) lead = 1;
    else if (pose == Pose::FixedRotation) lead = 3;
    if (recs.size() < size_t(lead + 1)) throw Error("bone track without keys");

    auto floats = [&](const uint8_t* b) {
        std::vector<float> v(static_cast<size_t>(width));
        for (int i = 0; i < width; ++i) v[size_t(i)] = f32at(b, size_t(skip + i) * 4);
        return v;
    };

    std::vector<float> shared;
    for (int i = 0; i < lead; ++i) {
        std::vector<float> f = floats(recs[size_t(i)]);
        shared.push_back(f[0]); shared.push_back(f[1]); shared.push_back(f[2]);
    }

    Track t;
    t.kind = kind;
    t.pose = pose;
    for (size_t k = size_t(lead); k < recs.size(); ++k) {
        const uint8_t* b = recs[k];
        double gap;
        if (skip == 2) { std::memcpy(&gap, b, 8); }
        else { float g = f32at(b, 0); gap = double(g); }
        t.gaps.push_back(gap);
        std::vector<float> v = floats(b);
        float matrix[16];
        switch (pose) {
            case Pose::Matrix:
                for (int i = 0; i < 16; ++i) matrix[i] = v[size_t(i)];
                break;
            case Pose::Affine:
                matrix3(v.data(), v.data() + 9, matrix);
                break;
            case Pose::FixedPosition:
                matrix3(v.data(), shared.data(), matrix);
                break;
            case Pose::FixedRotation:
                matrix3(shared.data(), v.data(), matrix);
                break;
            case Pose::QuatPosition:
                quaternion(v.data(), v.data() + 4, matrix);
                break;
            case Pose::QuatFixedPosition:
                quaternion(v.data(), shared.data(), matrix);
                break;
            case Pose::Position5: {
                float ident[9] = {1,0,0, 0,1,0, 0,0,1};
                float pos[3] = {v[0], v[1], v[2]};
                matrix3(ident, pos, matrix);
                matrix[3] = v[3];
                matrix[7] = v[4];
                break;
            }
        }
        Key key;
        std::memcpy(key.matrix, matrix, sizeof matrix);
        size_t at = size_t(skip + width) * 4;
        auto intAt = [&](size_t o) { int32_t v32; std::memcpy(&v32, b + o, 4); return float(v32); };
        key.visible = extra > 0 ? intAt(at) : 1.0f;
        key.frame = extra > 1 ? f32at(b, at + 4) : 0.0f;
        key.frames = extra > 1 ? intAt(at + 8) : 1.0f;
        t.keys.push_back(key);
    }
    return t;
}

}  // namespace

Animation readAnimation(const std::vector<uint8_t>& data) {
    Reader r(data);
    r.magic(0x18, kAnimSolMagic);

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
    if (!v18 && !v21) throw Error("unknown animation material version");

    Animation a;
    a.version = v18 ? SceneVersion::V18 : SceneVersion::V21;
    if (v18) r.skip(0x24); else { r.skip(0x20); a.flags = r.u32(); }
    a.unk0 = r.u32();
    a.duration = r.f32();
    size_t n = r.count();
    r.u32();  // runtime pointer
    bool long_ = !v18 && (a.unk0 & 1u) != 0;
    uint32_t maxKind = v18 ? 6u : 39u;
    a.bones.reserve(n);
    for (size_t i = 0; i < n; ++i) a.bones.push_back(readTrack(r, long_, maxKind));
    a.morphHeader = r.vec(0x10);
    a.morphMeshes = readMeshes(r);
    // params
    size_t nparams = r.count();
    for (size_t i = 0; i < nparams; ++i) {
        const uint8_t* raw = r.bytes(0x5c);
        ParamTrack p;
        p.raw.assign(raw, raw + 0x5c);
        p.name = Reader::cstr(raw + 4, 0x40);
        size_t nk = Reader::count_at(raw, 0x54);
        p.kind = Reader::u32_at(raw, 0x50);
        p.duration = Reader::f32_at(raw, 0x4c);
        auto krecs = r.records(nk, 0x14);
        for (const uint8_t* k : krecs) {
            std::array<float, 5> key{};
            for (int j = 0; j < 5; ++j) key[size_t(j)] = f32at(k, size_t(j) * 4);
            p.keys.push_back(key);
        }
        a.params.push_back(std::move(p));
    }
    a.maxTime = r.f32();
    size_t nb = r.count();
    for (const uint8_t* rec : r.records(nb, 0x28)) {
        std::vector<float> b(10);
        for (int i = 0; i < 10; ++i) b[size_t(i)] = f32at(rec, size_t(i) * 4);
        a.bounds.push_back(std::move(b));
    }
    if (v21) {
        if (a.flags & 0x1000000u) {
            // double times
            for (size_t i = 0; i < nb; ++i) {
                double v;
                const uint8_t* p = r.bytes(8);
                std::memcpy(&v, p, 8);
                a.boundGaps.push_back(v);
            }
        } else if (a.flags & 0x400000u) {
            auto fs = r.f32s(nb);
            for (float v : fs) a.boundGaps.push_back(double(v));
        } else {
            a.boundGaps.assign(nb, nb > 0 ? double(a.maxTime) / double(nb) : 0.0);
        }
    } else {
        a.boundGaps.assign(nb, nb > 0 ? double(a.maxTime) / double(nb) : 0.0);
    }
    a.totalBounds = r.vec(0x28);
    if (v21 && (a.flags & kBlocksFlag)) a.blocks = readBlocks(r);
    return a;
}

}  // namespace sushi
