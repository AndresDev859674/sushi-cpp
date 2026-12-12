#pragma once

// `.spg` particle systems: text description, shader header, textures, curves,
// and the fixed-step simulation used to draw them at any moment of the show.

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "anim.hpp"
#include "shader_header.hpp"
#include "texture.hpp"

namespace sushi::particles {

struct Node {
    std::vector<std::string> words;
    std::vector<Node> children;

    const Node* child(const std::string& name) const;
    std::vector<const Node*> all(const std::string& name) const;
    std::vector<float> numbers() const;
    float number(const std::string& name, float or_) const;
    bool is(const std::string& name) const;
};

// One ParticleSystem of a `.spg` file.
struct Source {
    Node text;
    ShaderHeader header;
    std::vector<SushiTexture> textures;
    std::vector<std::vector<glm::vec4>> curves;   // curves[row][step]
};

std::vector<Source> readParticles(const std::vector<uint8_t>& data);

// Which particle program a system's shader needs.
enum class ShaderKind { Billboard, Splash, SplashAdditive, Droplets };
ShaderKind shaderKindForName(const std::string& shaderName);

struct Particle {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    float age = 0.0f;
    float life = 1.0f;
    glm::vec4 color{1.0f};
    float size = 1.0f;
    float texFrame = 0.0f;
    float firstFrame = 0.0f;
    glm::vec4 rotation{0.0f};
    uint32_t id = 0;
};

// Animation supplier for `Animation` nodes inside particle transforms.
using ClipLookup = std::function<std::shared_ptr<Clip>(const std::string&)>;

class System {
public:
    System(const Source& source, float start, float end, uint32_t seed, const ClipLookup& clipLookup);
    ~System();

    // Brings the particles to a show time; false outside the system's time.
    bool go(float time);

    bool enabled = false;
    bool sort = false;
    glm::vec2 tile{1.0f, 1.0f};
    std::vector<Particle> particles;
    std::vector<std::pair<std::string, float>> params;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace sushi::particles
