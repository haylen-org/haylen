#pragma once

#include <cstddef>

#include "haylen/debug/StatsSource.hpp"

namespace haylen::graphics {

class FrameComposer;
class FrameTarget;

// A renderer that draws into the frame that `FrameComposer` composes, such as the 2D renderer or the 3D renderer of the engine or a renderer of a plugin. It records entries, such as the canvases of 2D or the views of 3D, which the composer orders with the entries of every other source, and it adds the passes that render them to the render graph of the frame when the composer asks, on the frame thread. It reports the counters of its last frame, which the composer adds to its own.
class FrameSource : public debug::StatsSource {
  public:
    // Starts the frame, which the composer begins with the viewport and the clear color of the frame.
    virtual void beginFrame(FrameComposer& composer) = 0;

    // Ends the entry the source has open, as a capture begins or ends, so what the app draws next opens an entry in the new destination.
    virtual void closeEntry() = 0;

    // Makes the render targets of the passes of the frame and hands the composer the pixels of the images that the frame writes, before the textures of the frame upload.
    virtual void prepare(FrameComposer& composer) = 0;

    // Writes the buffers of the frame once the textures uploaded, before the passes of the frame.
    virtual void upload(FrameComposer& composer) = 0;

    // Whether an entry of the screen reads what lies under it in its destination, such as glass, so the screen draws into an image of its own first.
    [[nodiscard]] virtual bool readsScreen() const = 0;

    // Whether the entries of the source test or write the depth or the stencil of the window, as a renderer that draws solid shapes straight into it does. While every source of the frame answers no, the window has its color alone and `FramePass::colorOnly` tells the source so, whose pipelines then are `colorOnly` too.
    [[nodiscard]] virtual bool usesWindowDepth() const {
        return true;
    }

    // Adds to the render graph the passes of its own that an entry needs before it reaches its destination, such as the light pass of a lit canvas or the pass of a render target canvas, in the order the entries began. The graph runs them once every source added its passes, so their functions read what the source holds then.
    virtual void addOffscreenPasses(FrameComposer& composer, std::size_t entry) = 0;

    // Adds the passes that draw an entry over its destination.
    virtual void addCompositePasses(FrameComposer& composer, std::size_t entry, FrameTarget& target) = 0;

    // Drops what the frame recorded, after the frame was submitted or failed, so the next frame starts clean.
    virtual void endFrame() noexcept = 0;
};

} // namespace haylen::graphics
