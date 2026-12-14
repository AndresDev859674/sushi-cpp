#include "sds_render_graph.hpp"

#include <algorithm>

namespace sushi::sds {

RenderTargetDesc& RenderGraph::createColorBuffer(const std::string& name, int w, int h, uint32_t format, bool autoMipgen) {
    auto it = std::find_if(targets_.begin(), targets_.end(), [&](const RenderTargetDesc& t) { return t.name == name; });
    if (it != targets_.end()) {
        it->kind = TargetKind::Color;
        it->width = w; it->height = h; it->format = format; it->autoMipgen = autoMipgen;
        return *it;
    }
    RenderTargetDesc t;
    t.name = name; t.kind = TargetKind::Color; t.width = w; t.height = h; t.format = format; t.autoMipgen = autoMipgen;
    targets_.push_back(t);
    return targets_.back();
}

RenderTargetDesc& RenderGraph::createZBuffer(const std::string& name, int w, int h, int depthBits) {
    auto it = std::find_if(targets_.begin(), targets_.end(), [&](const RenderTargetDesc& t) { return t.name == name; });
    if (it != targets_.end()) {
        it->kind = TargetKind::Depth;
        it->width = w; it->height = h; it->depthBits = depthBits;
        return *it;
    }
    RenderTargetDesc t;
    t.name = name; t.kind = TargetKind::Depth; t.width = w; t.height = h; t.depthBits = depthBits;
    targets_.push_back(t);
    return targets_.back();
}

const RenderTargetDesc* RenderGraph::findTarget(const std::string& name) const {
    for (const RenderTargetDesc& t : targets_) if (t.name == name) return &t;
    return nullptr;
}

void RenderGraph::command(PassCommand cmd) { commands_.push_back(std::move(cmd)); }

void RenderGraph::clear() { targets_.clear(); commands_.clear(); }

}  // namespace sushi::sds
