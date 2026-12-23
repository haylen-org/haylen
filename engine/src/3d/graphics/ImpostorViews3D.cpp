#include "3d/graphics/ImpostorViews3D.hpp"

#include <cmath>

namespace haylen::graphics3d {

ImpostorViews3D::Frame ImpostorViews3D::getFrame(std::size_t column, std::size_t row) const noexcept {
    const math::Vec3 toward = getDirection(column, row);
    const float level = std::hypot(toward.x, toward.z);
    const math::Vec3 right = level > 1.0e-4F ? math::Vec3{toward.z / level, 0.0F, -toward.x / level} : math::Vec3::right();
    return {.right = right, .up = math::Vec3::cross(toward, right), .toward = toward};
}

math::Vec3 ImpostorViews3D::getDirection(std::size_t column, std::size_t row) const noexcept {
    const float across = static_cast<float>(column) / static_cast<float>(side - 1) * 2.0F - 1.0F;
    const float down = static_cast<float>(row) / static_cast<float>(side - 1) * 2.0F - 1.0F;
    if (hemisphere) {
        const float x = (across + down) * 0.5F;
        const float z = (across - down) * 0.5F;
        return math::Vec3{x, 1.0F - std::abs(x) - std::abs(z), z}.getNormalized();
    }

    // The lower half of the octahedron folds out into the corners of the square.
    const float height = 1.0F - std::abs(across) - std::abs(down);
    if (height >= 0.0F) {
        return math::Vec3{across, height, down}.getNormalized();
    }

    return math::Vec3{std::copysign(1.0F - std::abs(down), across), height, std::copysign(1.0F - std::abs(across), down)}.getNormalized();
}

} // namespace haylen::graphics3d
