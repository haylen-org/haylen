#pragma once

#include <string_view>

#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/RenderGraph.hpp"

namespace haylen::graphics {

// A destination of the frame in its render graph, the image of a capture or of the screen or the swapchain of the window, which `FrameComposer` clears in a pass of its own and which the entries draw over one after another. The passes of the entries that follow each other run in one pass of the device, and an entry that samples what lies under it, such as glass, ends that pass. It stays valid and in its place until the frame ends, so the functions of the passes keep a reference to it.
class FrameTarget final {
  public:
    FrameTarget(RenderGraph& renderGraph, RenderGraph::Resource resource, const FramePass& framePass) noexcept : graph(&renderGraph), image(resource), pass(framePass) {}

    [[nodiscard]] const FramePass& getPass() const noexcept {
        return pass;
    }

    // What the passes added so far draw, which a later pass samples or draws over.
    [[nodiscard]] RenderGraph::Resource getImage() const noexcept {
        return image;
    }

    // Takes the version that passes which the caller added to the graph itself drew over the image.
    void setImage(RenderGraph::Resource value) noexcept {
        image = value;
    }

    // Adds a pass that draws over what the destination holds.
    RenderGraph::Pass addPass(std::string_view name, RenderGraph::Execute execute);

  private:
    RenderGraph* graph;
    RenderGraph::Resource image;
    FramePass pass;
};

} // namespace haylen::graphics
