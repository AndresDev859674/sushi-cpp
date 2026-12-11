#include "camera.hpp"

#include <algorithm>
#include <cmath>

namespace sushi {

glm::mat4 Lens::projection(float fovDegrees, float aspect, float window) const {
    float half = std::tan(glm::radians(fovDegrees) * 0.5f);
    float x = half * std::max(window / kOriginalAspect, 1.0f);
    float y = x / aspect;
    float depth = far - near;
    float invX = 1.0f / x, invY = 1.0f / y;
    glm::mat4 p(0.0f);
    p[0][0] = invX;
    p[1][1] = invY;
    p[2][2] = -far / depth;
    p[2][3] = -1.0f;
    p[3][2] = -near * far / depth;
    return p;
}

glm::mat4 Lens::toOpenGL(const glm::mat4& projWgpuDepth) {
    glm::mat4 c(1.0f);
    c[2][2] = 2.0f;
    c[3][2] = -1.0f;
    return c * projWgpuDepth;
}

// Catmull-Rom through p[1] and p[2].
template <typename V>
V spline(V a, V b, V c, V d, float t) {
    float t2 = t * t, t3 = t2 * t;
    return (b + ((c - a) * t + (a * 2.0f - b * 5.0f + c * 4.0f - d) * t2 + (b * 3.0f - a - c * 3.0f + d) * t3) *
                      0.5f);
}

Camera Camera::onPath(const FlyPath& path, float time, float fov) {
    Camera out;
    if (path.frames.empty()) { out.fov = fov; return out; }
    const auto& frames = path.frames;
    size_t last = frames.size() - 1;
    float tmax = path.length() / path.step;
    float f = std::min(std::max(time, 0.0f) / path.step, tmax);
    size_t i = path.sample(size_t(f));
    float t = 0.0f;
    if (i == last || frames[i].flag != 0) t = 0.0f;
    else t = f - std::floor(f);
    size_t before = (i == 0 || frames[i - 1].flag != 0) ? i : i - 1;
    size_t next = t == 0.0f ? i : i + 1;
    if (next > last) next = last;
    size_t after;
    if (next == last || frames[next].flag != 0) after = next;
    else after = next + 1;
    if (after > last) after = last;
    size_t all[4] = {before, i, next, after};

    glm::vec3 pos[4];
    glm::vec4 quat[4];
    glm::quat here(frames[i].quat[3], frames[i].quat[0], frames[i].quat[1], frames[i].quat[2]);
    for (int k = 0; k < 4; ++k) {
        const PathFrame& fr = frames[all[k]];
        pos[k] = glm::vec3(fr.pos[0], fr.pos[1], fr.pos[2]);
        glm::quat q(fr.quat[3], fr.quat[0], fr.quat[1], fr.quat[2]);
        float dot = glm::dot(q, here);
        if (dot < 0.0f) q = -q;
        quat[k] = glm::vec4(q.x, q.y, q.z, q.w);
    }
    auto mix = [&](auto v /*fn(size_t)->float*/) { return v(i) * (1.0f - t) + v(next) * t; };

    out.position = spline(pos[0], pos[1], pos[2], pos[3], t);
    glm::vec4 q4 = spline(quat[0], quat[1], quat[2], quat[3], t);
    out.rotation = glm::normalize(glm::quat(q4.w, q4.x, q4.y, q4.z));
    if (frames[i].fov > 0.0f) {
        out.fov = mix([&](size_t k) { return frames[k].fov; });
    } else out.fov = fov;
    for (int c = 0; c < 3; ++c) out.focus[c] = mix([&](size_t k) { return frames[k].focus[c]; });
    return out;
}

glm::mat4 Camera::view() const { return glm::mat4_cast(rotation) * glm::translate(glm::mat4(1.0f), -position); }

glm::vec3 Camera::forward() const { return glm::normalize(glm::mat3_cast(rotation) * glm::vec3(0.0f, 0.0f, -1.0f)); }

void Orbit::rotate(float dx, float dy) {
    yaw -= dx;
    pitch = std::clamp(pitch + dy, -80.0f, 80.0f);
}
void Orbit::zoom(float amount) { zoomAmount = std::clamp(zoomAmount + amount, -2.0f, 0.9f); }

Camera Orbit::camera(const Camera& show) const {
    glm::quat back = glm::inverse(show.rotation);
    float distance = show.focus[0] > 1.0f ? show.focus[0] : 150.0f;
    distance = std::min(distance, 2000.0f);
    glm::vec3 target = show.position + back * glm::vec3(0.0f, 0.0f, -distance);
    glm::quat turn = glm::angleAxis(glm::radians(yaw), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::vec3 pitchAxis = back * glm::vec3(1.0f, 0.0f, 0.0f);
    glm::quat tilt = glm::angleAxis(-glm::radians(pitch), pitchAxis);
    glm::vec3 away = (turn * (tilt * (show.position - target))) * (1.0f - zoomAmount);
    Camera out = show;
    out.position = target + away;
    out.rotation = glm::inverse(glm::normalize(turn * tilt * back));
    return out;
}

void FreeFly::look(float dx, float dy, float sensitivity) {
    yaw -= dx * sensitivity;
    pitch -= dy * sensitivity;
    pitch = std::clamp(pitch, -89.0f, 89.0f);
    while (yaw > 360.0f) yaw -= 360.0f;
    while (yaw < -360.0f) yaw += 360.0f;
}

void FreeFly::move(float fwd, float rgt, float up, float speed, float dt) {
    Camera tmp; tmp.rotation = glm::normalize(glm::angleAxis(glm::radians(yaw), glm::vec3(0.0f, 1.0f, 0.0f)) *
                                                glm::angleAxis(glm::radians(pitch), glm::vec3(1.0f, 0.0f, 0.0f)));
    glm::vec3 f = tmp.forward();
    glm::vec3 r = glm::normalize(glm::cross(f, glm::vec3(0.0f, 1.0f, 0.0f)));
    if (!std::isfinite(r.x)) r = glm::vec3(1.0f, 0.0f, 0.0f);
    glm::vec3 u(0.0f, 1.0f, 0.0f);
    float dist = speed * dt;
    position += (f * fwd + r * rgt + u * up) * dist;
}

Camera FreeFly::camera(const Camera& seed) const {
    Camera out = seed;
    out.position = position;
    out.rotation = glm::normalize(glm::angleAxis(glm::radians(yaw), glm::vec3(0.0f, 1.0f, 0.0f)) *
                                   glm::angleAxis(glm::radians(pitch), glm::vec3(1.0f, 0.0f, 0.0f)));
    if (fov > 0.0f) out.fov = fov;
    return out;
}

void FreeFly::reset(const Camera& seed) {
    position = seed.position;
    // derive yaw/pitch from seed rotation forward vector
    glm::vec3 f = seed.forward();
    pitch = glm::degrees(std::asin(std::clamp(f.y, -1.0f, 1.0f)));
    yaw = glm::degrees(std::atan2(-f.x, -f.z));
    fov = seed.fov;
}
void FreeFly::reset() { position = glm::vec3(0); yaw = pitch = 0; }

}  // namespace sushi
