#pragma once

#include <cstddef>

namespace haylen::graphics {

class FrameComposer;
struct FramePass;

// A renderer that draws into the frame that `FrameComposer` composes, such as the 2D renderer or the 3D renderer of the engine or a renderer of a plugin. It records entries, such as the canvases of 2D or the views of 3D, which the composer orders with the entries of every other source, and it renders them when the composer asks, on the frame thread.
class FrameSource {
  public:
    FrameSource() = default;
    virtual ~FrameSource() = default;

    FrameSource(const FrameSource&) = delete;
    FrameSource& operator=(const FrameSource&) = delete;

    // Starts the frame, which the composer begins with the viewport and the clear color of the frame.
    virtual void beginFrame(FrameComposer& composer) = 0;

    // Ends the entry the source has open, as a capture begins or ends, so what the app draws next opens an entry in the new destination.
    virtual void closeEntry() = 0;

    // Makes the render targets of the passes of the frame and hands the composer the pixels of the images that the frame writes, before the textures of the frame upload.
    virtual void prepare(FrameComposer& composer) = 0;

    // Writes the buffers of the frame once the textures uploaded.
    virtual void upload(FrameComposer& composer) = 0;

    // Whether an entry of the screen reads what lies under it in its destination, such as glass, so the screen draws into an image of its own first.
    [[nodiscard]] virtual bool readsScreen() const = 0;

    // Renders the passes of its own that an entry needs before it reaches its destination, such as the light pass of a lit canvas or a render target canvas, in the order the entries began.
    virtual void renderOffscreen(FrameComposer& composer, std::size_t entry) = 0;

    // Draws an entry into the pass of its destination, which the composer opened.
    virtual void composite(FrameComposer& composer, std::size_t entry, const FramePass& pass) = 0;

    // Drops what the frame recorded, after the frame was submitted or failed, so the next frame starts clean.
    virtual void endFrame() noexcept = 0;
};

} // namespace haylen::graphics
