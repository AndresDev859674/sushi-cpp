#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "mesh.hpp"
#include "object.hpp"

namespace sushi {

enum class Pose {
    Matrix,        // type1 base: 4x4 matrix
    Affine,        // 3x3 rows + translation
    FixedPosition, // shared translation; 3x3 per key
    FixedRotation, // shared 3x3; translation per key
    QuatPosition,  // quaternion + translation
    QuatFixedPosition,  // shared translation; quaternion per key
    Position5,     // translation + two more numbers (shear)
};

struct Key {
    float matrix[16];   // row-vector-converted column-major matrix; we store glm-style column-major floats
    float visible = 1.0f;
    float frame = 0.0f;
    float frames = 1.0f;
};

struct Track {
    uint32_t kind = 0;
    Pose pose = Pose::Matrix;
    std::vector<double> gaps;   // seconds to next key; last has -1
    std::vector<Key> keys;
};

struct ParamTrack {
    std::vector<uint8_t> raw;   // 0x5c
    std::string name;
    std::vector<std::array<float, 5>> keys;  // seconds to next, then four components
    uint32_t kind = 0;          // +0x50: 1 int, 2 float, 3 vector
    float duration = 0.0f;      // +0x4c
};

struct Animation {
    uint32_t flags = 0;
    SceneVersion version = SceneVersion::V21;
    uint32_t unk0 = 0;
    float duration = 0.0f;   // seconds; sample time wraps modulo this
    std::vector<Track> bones;
    std::vector<uint8_t> morphHeader;  // 0x10
    std::vector<Mesh> morphMeshes;
    std::vector<ParamTrack> params;
    float maxTime = 0.0f;
    std::vector<std::vector<float>> bounds;  // 10 floats each
    std::vector<double> boundGaps;
    std::vector<uint8_t> totalBounds;  // 0x28
    std::vector<Object::Blocks> blocks;
};

Animation readAnimation(const std::vector<uint8_t>& data);

// --- sampling (sushi-engine object.rs) ---

// Finds key covering `time`, fraction into it; gaps yields seconds from each key to next.
std::pair<size_t, float> locate(const float* gaps, size_t count, float time);
std::pair<size_t, float> locate(const std::vector<float>& gaps, float time);

class Times {
public:
    Times() = default;
    explicit Times(const std::vector<double>& gaps);
    // `gaps` are seconds from each to next; last key's gap (-1) is used by callers but key starts accumulate.
    std::pair<size_t, float> locate(float time) const;  // uses key start times
    size_t size() const { return starts_.size(); }
private:
    std::vector<double> starts_;  // key start times accumulated from gaps; gaps including last -1 simply not added if <=0? Rust adds -1!
};

float wrap(float time, float end);

struct Place {
    float matrix[16];   // column-major
    float visible = 1.0f;
    float frame = 0.0f;
    float frames = 1.0f;
};

class Clip {
public:
    Clip() = default;
    explicit Clip(const Animation& a);

    float wrap(float time) const { return ::sushi::wrap(time, duration_); }
    float duration() const { return duration_; }
    std::vector<Place> bones(float time) const;
    Place bone(size_t index, float time) const;
    bool visible(float time) const;
    // Animated shader params by name; output value[4].
    // returns list of (name, value)
    std::vector<std::pair<std::string, std::array<float, 4>>> params(float time) const;
    // Bounding box + sphere; min,max,center,radius
    bool bounds(float time, float outMin[3], float outMax[3], float outCenter[3], float& outRadius) const;

private:
    float duration_ = 0.0f;
    struct BoneRec { Times times; std::vector<Key> keys; };
    std::vector<BoneRec> bones_;
    std::vector<ParamTrack> params_;
    bool hasVisibility_ = false;
    ParamTrack visibility_;
    std::vector<std::array<float, 10>> bounds_;
    Times boundTimes_;
    float boundsEnd_ = 0.0f;
};

}  // namespace sushi
