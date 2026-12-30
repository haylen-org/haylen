#pragma once

#include <cstddef>
#include <cstdint>

#include "haylen/gpu/Device.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

// Where the passes of the entries of a destination of the frame draw: the image of a capture or of the screen, or the swapchain of the window, whose alpha stays 1 unless the window is transparent.
struct FramePass {
    enum class Kind : std::uint8_t {
        Image,
        Swapchain,
    };

    Kind kind = Kind::Swapchain;
    bool transparent = false;

    // Whether a pass into the swapchain has its color alone, without a depth and a stencil, so the pipelines and the bundles of its draws are `colorOnly` too. A pass has a depth and a stencil as long as a source of the frame uses them.
    bool colorOnly = false;

    // The destination of the pass, 0 for the screen or a capture counted from 1, as `FrameComposer::addEntry` returns it.
    std::size_t destination = 0;

    // The format and the sample count of the color of an image, which the pipelines of its draws take.
    gpu::Device::PixelFormat color = gpu::Device::PixelFormat::Rgba8;
    int samples = 1;

    // The pixels of the destination, the whole image or the framebuffer of the window.
    math::Rect2D bounds{};
};

} // namespace haylen::graphics
