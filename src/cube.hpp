#pragma once

#include <vector>

#include <glm/glm.hpp>

#include "gl.hpp"
#include "renderer.hpp"

namespace sushi {

// Floating, rotating cube test mode. Self-contained debug/example helper rendered
// through the Sushi engine's OpenGL 2.1 / GLSL 120 pipeline (same shader path,
// camera and projection conventions). Standard demo playback is untouched when disabled.
class FloatingCube {
public:
    bool init();          // builds canonical cube mesh + checkerboard texture
    DrawCall drawCall(float time, const glm::vec3& position = glm::vec3(0.0f, 0.0f, 0.0f), float size = 1.0f) const;
    // Convenience: render just the floating rotating cube through `engine`.
    void render(SushiEngine& engine, const Camera& camera, float time, int width, int height,
                const glm::vec3& position = glm::vec3(0.0f, 0.0f, 0.0f)) const;
    void release();   // free GL resources; call before destroying the GL context

private:
    std::unique_ptr<gl::Mesh> mesh_;
    std::unique_ptr<gl::Texture> texture_;
    bool ready_ = false;
};

// Builds canonical cube vertices (24, per-face normals + UVs) and 36 indices.
void makeCube(std::vector<gl::CanonicalVertex>& verts, std::vector<uint32_t>& indices);

}  // namespace sushi
