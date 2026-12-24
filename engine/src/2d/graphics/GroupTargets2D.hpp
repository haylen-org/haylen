#pragma once

#include <cstddef>

#include "2d/graphics/GraphImage2D.hpp"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::graphics2d {

// The images of one group of a frame: the image it draws into with the pixel size of its pass, which frames keep, and the blur of its filter and the blur of its drop shadow, which live in the render graph of the frame.
struct GroupTargets2D {
    graphics::RenderTarget image;
    GraphImage2D blur{};
    GraphImage2D shadow{};

    // The bytes of color that the image holds, four for each pixel.
    [[nodiscard]] std::size_t getBytes() const noexcept {
        return image.isValid() ? static_cast<std::size_t>(image.getWidth()) * static_cast<std::size_t>(image.getHeight()) * 4U : 0U;
    }
};

} // namespace haylen::graphics2d
