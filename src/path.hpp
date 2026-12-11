#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sushi {

// Camera fly path (.pth, text).
struct PathFrame {
    float pos[3] = {0, 0, 0};
    float fov = -1.0f;      // -1 throughout the demo: use default FOV
    int flag = 0;           // 1 on last sample of a shot; next sample starts another
    float focus[3] = {0, 0, 0};  // distance in focus, f-stop, focal length mm
    float quat[4] = {0, 0, 0, 1};  // orientation quaternion (x,y,z,w)
};

struct FlyPath {
    float step = 1.0f;
    std::vector<PathFrame> frames;

    // Samples flagged as last of shot take no time.
    float length() const;
    // Sample shown at a moment: first of a shot rather than last before it.
    size_t sample(size_t moment) const;
};

FlyPath readPath(const std::string& text);

}  // namespace sushi
