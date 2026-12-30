#pragma once

#include <cstdint>

namespace haylen::graphics2d {

// Where a render pass draws, which decides the pixel formats and the write masks of the pipelines it uses: the swapchain of an opaque window, which keeps its alpha at 1, the swapchain of a transparent window, one offscreen color target, the four targets that a lit canvas fills at once, the scene and the emission of a lit canvas whose draws take the lights alike, or the light map.
enum class PassTarget2D : std::uint8_t {
    Swapchain,
    TransparentSwapchain,
    Offscreen,
    LitScene,
    LitColors,
    LightMap,
};

} // namespace haylen::graphics2d
