#include "haylen/3d/graphics/SplatData3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

#include "3d/graphics/SpzReader3D.hpp"

namespace haylen::graphics3d {

SplatData3D SplatData3D::fromSpz(std::span<const std::uint8_t> bytes, std::string_view file, Axes axes) {
    return SpzReader3D::read(bytes, file, axes);
}

math::Box3D SplatData3D::computeBounds() const noexcept {
    const float infinity = std::numeric_limits<float>::infinity();
    math::Box3D box{{infinity, infinity, infinity}, {-infinity, -infinity, -infinity}};
    for (std::size_t index = 0; index < positions.size(); ++index) {
        const math::Vec3 scale = scales[index];
        const float reach = std::max({scale.x, scale.y, scale.z}) * kCutoff;
        const math::Vec3 extent{reach, reach, reach};
        box.min = math::Vec3::min(box.min, positions[index] - extent);
        box.max = math::Vec3::max(box.max, positions[index] + extent);
    }

    return box;
}

void SplatData3D::validate() const {
    if (positions.empty()) {
        throw std::invalid_argument("A cloud of splats holds no splats. Give it at least one position.");
    }

    if (positions.size() > kMaxSplats) {
        throw std::invalid_argument(std::format("A cloud of splats holds {} splats, past the {} of one cloud. Split it into smaller clouds.", positions.size(), kMaxSplats));
    }

    if (rotations.size() != positions.size() || scales.size() != positions.size() || opacities.size() != positions.size()) {
        throw std::invalid_argument("A cloud of splats needs a rotation, a scale and an opacity for each of its positions.");
    }

    if (degree < 0 || degree > kMaxDegree) {
        throw std::invalid_argument(std::format("The degree of the spherical harmonics of a cloud of splats must lie between 0 and {}.", kMaxDegree));
    }

    if (harmonics.size() != positions.size() * getCoefficientCount(degree)) {
        throw std::invalid_argument(std::format("A cloud of splats of degree {} needs {} coefficients of its spherical harmonics for each splat.", degree, getCoefficientCount(degree)));
    }

    for (std::size_t index = 0; index < positions.size(); ++index) {
        const math::Quat& rotation = rotations[index];
        const math::Vec3 scale = scales[index];
        const bool finite = positions[index].isFinite() && scale.isFinite() && std::isfinite(rotation.x) && std::isfinite(rotation.y) && std::isfinite(rotation.z) && std::isfinite(rotation.w) && std::isfinite(opacities[index]);
        if (!finite) {
            throw std::invalid_argument(std::format("The splat {} of {} of a cloud holds a value that is not finite.", index + 1, positions.size()));
        }

        if (rotation.getLengthSquared() == 0.0F) {
            throw std::invalid_argument(std::format("The rotation of the splat {} of {} of a cloud has a length of 0, which turns it no way. Give it a unit quaternion.", index + 1, positions.size()));
        }

        if (scale.x < 0.0F || scale.y < 0.0F || scale.z < 0.0F) {
            throw std::invalid_argument(std::format("The scale of the splat {} of {} of a cloud is below 0 along an axis. Give each splat the standard deviations of its gaussian, which are 0 or more.", index + 1, positions.size()));
        }

        if (opacities[index] < 0.0F || opacities[index] > 1.0F) {
            throw std::invalid_argument(std::format("The opacity of the splat {} of {} of a cloud lies outside 0 to 1.", index + 1, positions.size()));
        }
    }

    for (const math::Vec3& coefficient : harmonics) {
        if (!coefficient.isFinite()) {
            throw std::invalid_argument("A coefficient of the spherical harmonics of a cloud of splats is not finite.");
        }
    }
}

} // namespace haylen::graphics3d
