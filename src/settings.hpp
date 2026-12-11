#pragma once

#include <string>
#include <vector>

namespace sushi {

// One camera path of a chapter and what is drawn along it.
struct Part {
    std::string script;   // frame script, and the call that draws a frame
    std::string call;
    std::string path;     // .pth file name
    bool hasObjects = false;
    std::string objects;  // list of objects file stem, if not first scene's
    bool hasLights = false;
    std::string lights;   // scene whose lights shine instead of current one's
};

struct ChapterEntry {
    std::string title;
    std::vector<Part> parts;
};

struct Settings {
    std::vector<std::string> scenes;  // file names without extension
    std::string quads = "Quad";
    float near = 1.0f;
    float far = 100000.0f;
    float fov = 50.0f;
    float film = 35.0f;
    float blur = 8.0f;
    float fadeIn = 0.0f;
    float fadeOut = 0.0f;
    float overlap = 0.0f;
    std::vector<ChapterEntry> chapters;
    // which ini key prefix each part used (script / scriptAppend); not needed downstream
};

Settings parseSettings(const std::string& text);

}  // namespace sushi
