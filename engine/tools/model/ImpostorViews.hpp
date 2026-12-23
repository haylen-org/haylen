#pragma once

#include <cstddef>

#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

// The views of an impostor, which lie in a square grid over an octahedron around the model or over its upper half alone, as the surface shader `octahedral3d` reads them. The row 0 lies at the top of the images.
class ImpostorViews final {
  public:
    // The axes of a view in the space of the model: along its width, up its height and toward the eye that saw it.
    struct Frame {
        math::Vec3 right;
        math::Vec3 up;
        math::Vec3 toward;
    };

    ImpostorViews(std::size_t viewsAlongSide, bool upperHalf) noexcept : side(viewsAlongSide), hemisphere(upperHalf) {}

    [[nodiscard]] std::size_t getSide() const noexcept {
        return side;
    }

    [[nodiscard]] Frame getFrame(std::size_t column, std::size_t row) const noexcept;

  private:
    [[nodiscard]] math::Vec3 getDirection(std::size_t column, std::size_t row) const noexcept;

    std::size_t side = 0;
    bool hemisphere = false;
};

} // namespace haylen::tools::model
