#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sushi::sds {

// Offscreen target requested by a `.sds` script. FBOs are realized lazily by
// the renderer so a script that creates many buffers does not allocate GPU
// memory it never draws into.
enum class TargetKind { Color, Depth };

struct RenderTargetDesc {
    std::string name;
    TargetKind kind = TargetKind::Color;
    int width = 0;
    int height = 0;
    uint32_t format = 0;
    int depthBits = 0;
    bool autoMipgen = false;
};

// One command from the script's frame function. The list is the render graph;
// the renderer decides which commands it can execute today.
enum class PassCommandKind {
    SetRenderTarget,
    SetViewport,
    SetViewportAbsolute,
    SetScissor,
    Clear,
    SetClearColor,
    SetClearZ,
    SetProjectionBasedOnViewport,
    DrawScene,
    DrawObjects,
    DrawQuad,
    DrawParticles,
    DrawReflections,
    Blit,
    DownsampleColorBuffer,
    SetCurrentScene,
    Other,
};

struct PassCommand {
    PassCommandKind kind = PassCommandKind::Other;
    std::string name;       // Sushi API name
    std::string target;     // primary render target / source
    std::string target2;    // depth target / destination
    std::string shader;     // DrawQuad shader
    std::string pass;       // DrawQuad pass
    std::vector<std::string> args;
    int x = 0, y = 0, w = 0, h = 0;
};

class RenderGraph {
public:
    RenderTargetDesc& createColorBuffer(const std::string& name, int w, int h, uint32_t format, bool autoMipgen = false);
    RenderTargetDesc& createZBuffer(const std::string& name, int w, int h, int depthBits);
    const RenderTargetDesc* findTarget(const std::string& name) const;
    void command(PassCommand cmd);
    void clear();
    void clearCommands() { commands_.clear(); }

    const std::vector<RenderTargetDesc>& targets() const { return targets_; }
    const std::vector<PassCommand>& commands() const { return commands_; }

private:
    std::vector<RenderTargetDesc> targets_;
    std::vector<PassCommand> commands_;
};

}  // namespace sushi::sds
