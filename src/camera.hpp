#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "path.hpp"

namespace sushi {

constexpr float kOriginalAspect = 4.0f / 3.0f;

// Values from Sushi2.ini.
struct Lens {
    float near = 10.0f;
    float far = 99999.0f;
    float film = 35.0f;   // width of film in mm; largest blur in pixels of 1024
    float blur = 8.0f;
    float maxDofBlur = 8.0f;

    // Right-handed; depth converted to OpenGL's [-1,1]; horizontal field of view in degrees.
    // `aspect` = viewport aspect; `window` = window aspect.
    // Wide windows show more at sides; narrow keep the 4:3 picture's width.
    glm::mat4 projection(float fov, float aspect, float window) const;
    // Convert a wgpu/D3D-style depth [0,1] projection to OpenGL depth [-1,1].
    static glm::mat4 toOpenGL(const glm::mat4& projWgpuDepth);
};

struct Camera {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};  // (w,x,y,z); Sushi files store (x,y,z,w)
    float fov = 50.0f;  // horizontal, degrees
    float focus[3] = {100.0f, 5.6f, 35.0f};

    // Samples the fly path with a spline through the 30 Hz samples.
    static Camera onPath(const FlyPath& path, float time, float fov);
    // Rotate after translating by -position.
    glm::mat4 view() const;
    glm::vec3 forward() const;
};

// Interactive camera: turns the show's own camera around what it looks at.
class Orbit {
public:
    void rotate(float dx, float dy);
    void zoom(float amount);  // positive moves closer; fraction of distance
    Camera camera(const Camera& show) const;
    float yaw = 0.0f, pitch = 0.0f, zoomAmount = 0.0f;
};

// Optional free-fly inspection camera (WASD + mouse).
class FreeFly {
public:
    void look(float dx, float dy, float sensitivity = 0.15f);
    void move(float forward, float right, float up, float speed, float dt);
    Camera camera(const Camera& seed) const;
    void reset(const Camera& seed);
    void reset();
    glm::vec3 position{0.0f};
    float yaw = 0.0f;    // degrees
    float pitch = 0.0f;  // degrees, clamped
    float fov = 50.0f;
};

}  // namespace sushi
