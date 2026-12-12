#pragma once

// Original-style startup screen: black background, title, status line, progress
// bar and version/copyright footer. The layout follows the strings and roles
// found in the original SushiDX.exe ("ATI Sushi Engine", "Loading...",
// "Warming Caches...", "Demo %s Engine %s", "(C) 2002 ATI Research, Inc.").

#include <memory>
#include <string>

#include "gl.hpp"

namespace sushi {

class LoadingScreen {
public:
    LoadingScreen();
    ~LoadingScreen();

    bool init();
    void shutdown();

    // Draw one frame. `progress` is 0..1. `title` is the demo title.
    void draw(const std::string& status, float progress, const std::string& title, int width, int height);

private:
    gl::Program program_;
    GLuint whiteTexture_ = 0;
    bool ready_ = false;
};

}  // namespace sushi
