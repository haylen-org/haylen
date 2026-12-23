#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The tints of a list of instances or copies in linear light, which decode the curve of sRGB again only for the tints that changed, since a frame that moves every instance seldom tints one.
class LinearTints3D final {
  public:
    // Keeps the tints of the entries that stay and makes the new ones white.
    void resize(std::size_t count);
    void set(std::size_t index, const math::Color& tint);

    // Takes a whole list with its count.
    void assign(std::span<const math::Color> tints);

    [[nodiscard]] std::span<const math::Color> getLinear() const noexcept {
        return linear;
    }

  private:
    std::vector<math::Color> encoded;
    std::vector<math::Color> linear;
};

} // namespace haylen::graphics3d
