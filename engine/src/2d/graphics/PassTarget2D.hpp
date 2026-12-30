#pragma once

#include <cstdint>

namespace haylen::graphics2d {

// Where a render pass draws, which decides the pixel formats and the write masks of the pipelines it uses: the swapchain of an opaque window, which keeps its alpha at 1, the swapchain of a transparent window, each with its depth and stencil or with its color alone, one offscreen color target, the four targets a lit canvas fills at once, or the light map.
enum class PassTarget2D : std::uint8_t {
    Swapchain,
    TransparentSwapchain,
    SwapchainColor,
    TransparentSwapchainColor,
    Offscreen,
    LitScene,
    LightMap,
};

} // namespace haylen::graphics2d
