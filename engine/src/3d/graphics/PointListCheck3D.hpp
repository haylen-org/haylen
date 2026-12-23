#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The checks of the lists that `LineData3D` and `PointData3D` hold for their points. Each one throws `std::invalid_argument` with a sentence that names what the lists belong to, such as `lines`.
class PointListCheck3D final {
  public:
    static void checkPoints(std::string_view owner, std::span<const math::Vec3> points);
    static void checkColors(std::string_view owner, std::span<const math::Color> colors, std::size_t points);

    // Checks one number for each point, or none, and that no number is below 0 where the list holds lengths.
    static void checkNumbers(std::string_view owner, std::string_view list, std::span<const float> numbers, std::size_t points, bool lengths);

  private:
    static void checkCount(std::string_view owner, std::string_view list, std::size_t count, std::size_t points);
};

} // namespace haylen::graphics3d
