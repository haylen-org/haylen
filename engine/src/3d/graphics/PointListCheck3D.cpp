#include "3d/graphics/PointListCheck3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void PointListCheck3D::checkPoints(std::string_view owner, std::span<const math::Vec3> points) {
    if (!std::ranges::all_of(points, &math::Vec3::isFinite)) {
        throw std::invalid_argument(std::format("The positions of the {} of 3D must be finite.", owner));
    }
}

void PointListCheck3D::checkCount(std::string_view owner, std::string_view list, std::size_t count, std::size_t points) {
    if (count != 0 && count != points) {
        throw std::invalid_argument(std::format("The {} of 3D hold {} positions and {} {}. Give one for each point, or none.", owner, points, count, list));
    }
}

void PointListCheck3D::checkColors(std::string_view owner, std::span<const math::Color> colors, std::size_t points) {
    checkCount(owner, "colors", colors.size(), points);

    // clang-format off
    const auto isFinite = [](const math::Color& color) {
        return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a);
    };
    // clang-format on
    if (!std::ranges::all_of(colors, isFinite)) {
        throw std::invalid_argument(std::format("The colors of the {} of 3D must be finite.", owner));
    }
}

void PointListCheck3D::checkNumbers(std::string_view owner, std::string_view list, std::span<const float> numbers, std::size_t points, bool lengths) {
    checkCount(owner, list, numbers.size(), points);
    if (!std::ranges::all_of(numbers, [lengths](float number) { return std::isfinite(number) && (!lengths || number >= 0.0F); })) {
        throw std::invalid_argument(std::format("The {} of the {} of 3D must be finite numbers{}.", list, owner, lengths ? " of 0 or more" : ""));
    }
}

} // namespace haylen::graphics3d
