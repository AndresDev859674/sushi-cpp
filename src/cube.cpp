#include "cube.hpp"

#include <glm/gtc/matrix_transform.hpp>

namespace sushi {

namespace {

void face(std::vector<gl::CanonicalVertex>& verts, std::vector<uint32_t>& indices, const glm::vec3& normal,
          const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d) {
    uint32_t base = uint32_t(verts.size());
    // choose a perpendicular tangent for completeness
    glm::vec3 t = glm::normalize(glm::abs(normal.y) < 0.9f ? glm::cross(glm::vec3(0, 1, 0), normal) : glm::cross(glm::vec3(1, 0, 0), normal));
    glm::vec3 bn = glm::normalize(glm::cross(normal, t));
    const glm::vec3* corners[4] = {&a, &b, &c, &d};
    const float uvs[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};   // Sushi/D3D top-left origin; shader flips V
    for (int i = 0; i < 4; ++i) {
        gl::CanonicalVertex v{};
        v.pos[0] = corners[i]->x; v.pos[1] = corners[i]->y; v.pos[2] = corners[i]->z;
        v.normal[0] = normal.x; v.normal[1] = normal.y; v.normal[2] = normal.z;
        v.uv[0] = uvs[i][0]; v.uv[1] = uvs[i][1];
        v.w[0] = 1.0f; v.w[1] = v.w[2] = v.w[3] = 0.0f;
        v.idx[0] = v.idx[1] = v.idx[2] = v.idx[3] = 0.0f;
        v.color[0] = v.color[1] = v.color[2] = v.color[3] = 1.0f;
        v.tangent[0] = t.x; v.tangent[1] = t.y; v.tangent[2] = t.z;
        v.binormal[0] = bn.x; v.binormal[1] = bn.y; v.binormal[2] = bn.z;
        verts.push_back(v);
    }
    // winding: D3D clockwise front faces; renderer sets glFrontFace(GL_CW); 
    // produce CW triangles as seen from outside. Faces are supplied CCW in construction;
    // swap here to CW order.
    // triangles (0,1,2) (0,2,3) -> CW swap to (0,2,1) (0,3,2)
    indices.push_back(base + 0); indices.push_back(base + 2); indices.push_back(base + 1);
    indices.push_back(base + 0); indices.push_back(base + 3); indices.push_back(base + 2);
}

}  // namespace

void makeCube(std::vector<gl::CanonicalVertex>& verts, std::vector<uint32_t>& indices) {
    verts.clear(); indices.clear();
    float h = 0.5f;
    // +X
    face(verts, indices, {1, 0, 0}, {h, -h, -h}, {h, -h, h}, {h, h, h}, {h, h, -h});
    // -X
    face(verts, indices, {-1, 0, 0}, {-h, -h, h}, {-h, -h, -h}, {-h, h, -h}, {-h, h, h});
    // +Y
    face(verts, indices, {0, 1, 0}, {-h, h, -h}, {h, h, -h}, {h, h, h}, {-h, h, h});
    // -Y
    face(verts, indices, {0, -1, 0}, {-h, -h, h}, {h, -h, h}, {h, -h, -h}, {-h, -h, -h});
    // +Z
    face(verts, indices, {0, 0, 1}, {-h, -h, h}, {-h, h, h}, {h, h, h}, {h, -h, h});
    // -Z
    face(verts, indices, {0, 0, -1}, {h, -h, -h}, {h, h, -h}, {-h, h, -h}, {-h, -h, -h});
}

bool FloatingCube::init() {
    std::vector<gl::CanonicalVertex> verts;
    std::vector<uint32_t> indices;
    makeCube(verts, indices);
    mesh_ = std::make_unique<gl::Mesh>();
    mesh_->upload(verts, indices);

    const int n = 16;
    std::vector<uint8_t> px(size_t(n) * n * 4);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            bool c = ((x / 4 + y / 4) & 1) != 0;
            size_t o = (size_t(y) * n + x) * 4;
            px[o] = c ? 255 : 32; px[o + 1] = c ? 64 : 200; px[o + 2] = c ? 32 : 220; px[o + 3] = 255;
        }
    texture_ = std::make_unique<gl::Texture>();
    texture_->uploadRgba8(n, n, px.data());
    ready_ = mesh_->valid();
    return ready_;
}

void FloatingCube::release() { mesh_.reset(); texture_.reset(); ready_ = false; }

DrawCall FloatingCube::drawCall(float time, const glm::vec3& position, float size) const {
    DrawCall call;
    call.mesh = mesh_.get();
    call.baseTexture = texture_ ? texture_->id() : 0;
    call.transparent = false;
    call.skinned = false;
    call.palette.assign(100, glm::mat4(1.0f));
    call.baseColor = glm::vec3(1.0f);
    call.specularColor = glm::vec3(1.0f);
    call.shininess = 64.0f;
    call.opacity = 1.0f;
    call.start = 0;
    call.count = uint32_t(mesh_ ? mesh_->indexCount() : 0);
    call.castsShadow = true;

    // floating rotation: slow spin + bob
    float angle = time * 60.0f;   // degrees per second
    glm::mat4 model(1.0f);
    model = glm::translate(model, position + glm::vec3(0.0f, 0.15f * std::sin(time * 1.3f), 0.0f));
    model = glm::rotate(model, glm::radians(angle), glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(angle * 0.7f), glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::scale(model, glm::vec3(size));
    call.model = model;
    return call;
}

void FloatingCube::render(SushiEngine& engine, const Camera& camera, float time, int width, int height,
                          const glm::vec3& position) const {
    if (!ready_) return;
    // camera framing handled by caller; render through engine shader path
    engine.render(camera, time, width, height, {drawCall(time, position, 1.0f)});
}

}  // namespace sushi
