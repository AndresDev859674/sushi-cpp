#include "loading.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "shaders.hpp"

namespace sushi {

namespace {

// 5x7 bitmap font, one glyph per line: character, then seven 5-bit rows.
const char* kFontSource =
    "A:01110,10001,10001,11111,10001,10001,10001\n"
    "B:11110,10001,10001,11110,10001,10001,11110\n"
    "C:01111,10000,10000,10000,10000,10000,01111\n"
    "D:11110,10001,10001,10001,10001,10001,11110\n"
    "E:11111,10000,10000,11110,10000,10000,11111\n"
    "F:11111,10000,10000,11110,10000,10000,10000\n"
    "G:01111,10000,10000,10111,10001,10001,01111\n"
    "H:10001,10001,10001,11111,10001,10001,10001\n"
    "I:11111,00100,00100,00100,00100,00100,11111\n"
    "J:00111,00010,00010,00010,00010,10010,01100\n"
    "K:10001,10010,10100,11000,10100,10010,10001\n"
    "L:10000,10000,10000,10000,10000,10000,11111\n"
    "M:10001,11011,10101,10101,10001,10001,10001\n"
    "N:10001,11001,10101,10011,10001,10001,10001\n"
    "O:01110,10001,10001,10001,10001,10001,01110\n"
    "P:11110,10001,10001,11110,10000,10000,10000\n"
    "Q:01110,10001,10001,10001,10101,10010,01101\n"
    "R:11110,10001,10001,11110,10100,10010,10001\n"
    "S:01111,10000,10000,01110,00001,00001,11110\n"
    "T:11111,00100,00100,00100,00100,00100,00100\n"
    "U:10001,10001,10001,10001,10001,10001,01110\n"
    "V:10001,10001,10001,10001,10001,01010,00100\n"
    "W:10001,10001,10001,10101,10101,10101,01010\n"
    "X:10001,10001,01010,00100,01010,10001,10001\n"
    "Y:10001,10001,01010,00100,00100,00100,00100\n"
    "Z:11111,00001,00010,00100,01000,10000,11111\n"
    "0:01110,10001,10011,10101,11001,10001,01110\n"
    "1:00100,01100,00100,00100,00100,00100,01110\n"
    "2:01110,10001,00001,00010,00100,01000,11111\n"
    "3:11111,00010,00100,00010,00001,10001,01110\n"
    "4:00010,00110,01010,10010,11111,00010,00010\n"
    "5:11111,10000,11110,00001,00001,10001,01110\n"
    "6:00110,01000,10000,11110,10001,10001,01110\n"
    "7:11111,00001,00010,00100,01000,01000,01000\n"
    "8:01110,10001,10001,01110,10001,10001,01110\n"
    "9:01110,10001,10001,01111,00001,00010,01100\n"
    " :00000,00000,00000,00000,00000,00000,00000\n"
    ".:00000,00000,00000,00000,00000,01100,01100\n"
    ",:00000,00000,00000,00000,01100,01100,00100\n"
    "::00000,01100,01100,00000,01100,01100,00000\n"
    "-:00000,00000,00000,11111,00000,00000,00000\n"
    "(:00010,00100,01000,01000,01000,00100,00010\n"
    "):01000,00100,00010,00010,00010,00100,01000\n"
    "/:00001,00010,00010,00100,01000,01000,10000\n"
    "%:11001,11010,00010,00100,01000,01011,10011\n"
    "+:00000,00100,00100,11111,00100,00100,00000\n"
    "!:00100,00100,00100,00100,00100,00000,00100\n"
    "?:01110,10001,00001,00010,00100,00000,00100\n"
    "':00100,00100,00000,00000,00000,00000,00000\n"
    "\":01010,01010,00000,00000,00000,00000,00000\n";

using Glyph = std::array<uint8_t, 7>;

const std::map<char, Glyph>& font() {
    static const std::map<char, Glyph> table = [] {
        std::map<char, Glyph> out;
        const char* p = kFontSource;
        while (*p) {
            const char* end = std::strchr(p, '\n');
            std::string line(p, end ? size_t(end - p) : std::strlen(p));
            if (line.size() >= 2 && line[1] == ':') {
                Glyph g{};
                size_t at = 2;
                for (int row = 0; row < 7; ++row) {
                    size_t comma = line.find(',', at);
                    std::string bits = line.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
                    uint8_t v = 0;
                    for (size_t k = 0; k < bits.size() && k < 5; ++k) v = uint8_t(v << 1 | (bits[k] == '1' ? 1 : 0));
                    g[size_t(row)] = v;
                    if (comma == std::string::npos) break;
                    at = comma + 1;
                }
                out[line[0]] = g;
            }
            if (!end) break;
            p = end + 1;
        }
        return out;
    }();
    return table;
}

struct Builder {
    int width = 1, height = 1;
    std::vector<float> vertices;   // x,y,u,v,r,g,b,a

    void quad(float x0, float y0, float x1, float y1, const float color[4]) {
        // Pixel coordinates from the top-left to clip space.
        auto px = [&](float x) { return x / float(width) * 2.0f - 1.0f; };
        auto py = [&](float y) { return 1.0f - y / float(height) * 2.0f; };
        float ax = px(x0), bx = px(x1), ay = py(y0), by = py(y1);
        const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        const float pos[4][2] = {{ax, ay}, {bx, ay}, {bx, by}, {ax, by}};
        const int order[6] = {0, 1, 2, 0, 2, 3};
        for (int k : order) {
            vertices.insert(vertices.end(), {pos[k][0], pos[k][1], uv[k][0], uv[k][1],
                                             color[0], color[1], color[2], color[3]});
        }
    }

    float textWidth(const std::string& text, float scale) {
        return text.empty() ? 0.0f : float(text.size()) * 6.0f * scale - scale;
    }

    void text(const std::string& text, float centerX, float topY, float scale, const float color[4]) {
        float x = centerX - textWidth(text, scale) * 0.5f;
        for (char ch : text) {
            char up = char(std::toupper(uint8_t(ch)));
            auto it = font().find(up);
            if (it != font().end()) {
                for (int row = 0; row < 7; ++row) {
                    uint8_t bits = it->second[size_t(row)];
                    for (int col = 0; col < 5; ++col) {
                        if (!(bits & (1u << (4 - col)))) continue;
                        float px = x + float(col) * scale;
                        float py = topY + float(row) * scale;
                        quad(px, py, px + scale, py + scale, color);
                    }
                }
            }
            x += 6.0f * scale;
        }
    }
};

}  // namespace

LoadingScreen::LoadingScreen() = default;
LoadingScreen::~LoadingScreen() { shutdown(); }

bool LoadingScreen::init() {
    if (ready_) return true;
    if (!program_.build(shaders::kOverlayVertex, shaders::kOverlayFragment, "sushi-loading")) return false;
    if (!gl::pfnGenBuffers) return false;
    glGenTextures(1, &whiteTexture_);
    glBindTexture(GL_TEXTURE_2D, whiteTexture_);
    const uint8_t white[4] = {255, 255, 255, 255};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    ready_ = true;
    return true;
}

void LoadingScreen::shutdown() {
    program_ = gl::Program();
    if (whiteTexture_) { glDeleteTextures(1, &whiteTexture_); whiteTexture_ = 0; }
    ready_ = false;
}

void LoadingScreen::draw(const std::string& status, float progress, const std::string& title, int width, int height) {
    if (!ready_ && !init()) return;
    width = std::max(1, width);
    height = std::max(1, height);

    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.015f, 0.015f, 0.02f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    Builder b;
    b.width = width;
    b.height = height;
    const float white[4] = {0.86f, 0.86f, 0.86f, 1.0f};
    const float dim[4] = {0.45f, 0.45f, 0.47f, 1.0f};
    const float red[4] = {0.72f, 0.03f, 0.03f, 1.0f};
    const float barBack[4] = {0.10f, 0.10f, 0.12f, 1.0f};
    const float barEdge[4] = {0.40f, 0.40f, 0.42f, 1.0f};

    float w = float(width), h = float(height);
    float titleScale = std::max(2.0f, std::round(h / 150.0f));
    float smallScale = std::max(1.0f, std::round(h / 300.0f));
    float midScale = std::max(2.0f, std::round(h / 220.0f));

    b.text("sushi-cpp", w * 0.5f, h * 0.14f, smallScale, dim);
    b.text("ATI SUSHI ENGINE", w * 0.5f, h * 0.19f, titleScale, white);
    b.text(title, w * 0.5f, h * 0.30f, midScale, red);
    b.text(status, w * 0.5f, h * 0.50f, midScale, white);

    float barX0 = w * 0.25f, barX1 = w * 0.75f, barY = h * 0.58f, barH = std::max(4.0f, h * 0.016f);
    b.quad(barX0 - 2, barY - 2, barX1 + 2, barY + barH + 2, barEdge);
    b.quad(barX0, barY, barX1, barY + barH, barBack);
    float fill = std::clamp(progress, 0.0f, 1.0f);
    if (fill > 0.0f) b.quad(barX0, barY, barX0 + (barX1 - barX0) * fill, barY + barH, red);
    char percent[16];
    std::snprintf(percent, sizeof percent, "%d%%", int(fill * 100.0f + 0.5f));
    b.text(percent, w * 0.5f, barY + barH + 12.0f, smallScale, dim);

    b.text("This its a community project", w * 0.5f, h * 0.86f, smallScale, dim);
    b.text("Not affiliated with ATI RESEARCH, INC.", w * 0.5f, h * 0.91f, smallScale, dim);

    GLuint vbo = 0;
    gl::pfnGenBuffers(1, &vbo);
    gl::pfnBindBuffer(GL_ARRAY_BUFFER, vbo);
    gl::pfnBufferData(GL_ARRAY_BUFFER, GLsizeiptr(b.vertices.size() * sizeof(float)), b.vertices.data(), GL_STREAM_DRAW);

    program_.use();
    if (gl::pfnActiveTexture) gl::pfnActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, whiteTexture_);
    program_.set1i("u_image", 0);

    gl::pfnVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(0));
    gl::pfnEnableVertexAttribArray(0);
    gl::pfnVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(8));
    gl::pfnEnableVertexAttribArray(1);
    gl::pfnVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void*>(16));
    gl::pfnEnableVertexAttribArray(2);
    for (int i = 3; i < 8; ++i) gl::pfnDisableVertexAttribArray(i);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(b.vertices.size() / 8));
    glDisable(GL_BLEND);

    for (int i = 0; i < 3; ++i) gl::pfnDisableVertexAttribArray(i);
    gl::pfnBindBuffer(GL_ARRAY_BUFFER, 0);
    if (gl::pfnDeleteBuffers) gl::pfnDeleteBuffers(1, &vbo);
}

}  // namespace sushi
