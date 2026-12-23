#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::graphics2d {

// The images of one group of a frame: the image it draws into with the pixel size of its pass, and the chains that the blur of its filter and the blur of its drop shadow shrink into, a pair of targets at half the size and a pair at each smaller size the radius reaches, which the group grows the first time it blurs. A progressive blur also keeps the atlas of its blurred sizes, and the image it makes of them.
struct GroupTargets {
    graphics::RenderTarget image;
    std::vector<std::array<graphics::RenderTarget, 2>> blur;
    std::vector<std::array<graphics::RenderTarget, 2>> shadow;
    graphics::RenderTarget blurAtlas;
    graphics::RenderTarget blurred;

    // The bytes of color that the images hold, four for each pixel.
    [[nodiscard]] std::size_t getBytes() const noexcept {
        std::size_t bytes = getBytes(image) + getBytes(blurAtlas) + getBytes(blurred);
        for (const std::vector<std::array<graphics::RenderTarget, 2>>* chain : {&blur, &shadow}) {
            for (const std::array<graphics::RenderTarget, 2>& pair : *chain) {
                bytes += getBytes(pair[0]) + getBytes(pair[1]);
            }
        }

        return bytes;
    }

  private:
    [[nodiscard]] static std::size_t getBytes(const graphics::RenderTarget& target) noexcept {
        return target.isValid() ? static_cast<std::size_t>(target.getWidth()) * static_cast<std::size_t>(target.getHeight()) * 4U : 0U;
    }
};

} // namespace haylen::graphics2d
