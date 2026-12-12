#pragma once

#include <string>

#include "gl.hpp"

namespace sushi {

    class LoadingScreen {
    public:
        LoadingScreen();
        ~LoadingScreen();

        bool init();
        void shutdown();

        void draw(const std::string& status, float progress, const std::string& title, int width, int height);

    private:
        gl::Program program_;
        GLuint atlasTexture_ = 0;
        bool ready_ = false;
    };

}  // namespace sushi
