#pragma once

#include <functional>

#include "haylen/gpu/Surface.hpp"

namespace haylen::platform {

// The canvas that a window of the page draws into, whose pixels only the page counts, since its box may end inside a point of the window, such as on a phone of 1080 pixels at the density 2.625, and whose drawing buffer the window sizes.
struct CanvasPixels {
    // The pixels of the screen under the canvas and those in each point.
    struct Count {
        int width = 0;
        int height = 0;
        float density = 1.0F;
    };

    // The size of a drawable that the canvas takes whole, since the browser stretches the drawing buffer over the box of the canvas.
    [[nodiscard]] static constexpr gpu::Surface::Size fill(const gpu::Surface::Size& drawable) noexcept {
        return {.width = drawable.width, .height = drawable.height, .windowWidth = drawable.width, .windowHeight = drawable.height};
    }

    std::function<Count()> getPixels{};
    std::function<void(const gpu::Surface::Size& size)> resize{};
};

} // namespace haylen::platform
