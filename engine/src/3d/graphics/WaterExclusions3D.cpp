#include "haylen/3d/graphics/WaterExclusions3D.hpp"

#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Each box takes three rows that turn a point of the world into the box, along its axes and divided by its half extents, so the box spans -1 to 1 on each axis.
void WaterExclusions3D::write(Material3D& material, std::span<const math::Obb3D> boxes) {
    if (boxes.size() > kMaxBoxes) {
        throw std::invalid_argument(std::format("The water surface cuts away at most {} boxes, while the list holds {}.", kMaxBoxes, boxes.size()));
    }

    const graphics::Shader& shader = material.getOptions().shader;
    if (!shader.isValid() || shader.findUniform("water_exclusions") == nullptr || shader.findUniform("water_exclusion_count") == nullptr) {
        throw std::invalid_argument("Only a material with the water surface shader of \"graphics3d.surfaceShader\" takes boxes that keep the water out.");
    }

    std::array<float, kMaxBoxes * kRowsPerBox * 4> rows{};
    for (std::size_t index = 0; index < boxes.size(); ++index) {
        const math::Obb3D& box = boxes[index];
        const math::Vec3 half = box.halfExtents;
        const float turn = box.rotation.getLength();
        const bool finite = box.center.isFinite() && half.isFinite() && std::isfinite(turn);
        if (!finite || turn <= 0.0F || half.x <= 0.0F || half.y <= 0.0F || half.z <= 0.0F) {
            throw std::invalid_argument("A box that keeps the water out needs a finite center and rotation and half extents above zero.");
        }

        const math::Quat rotation = box.rotation.getNormalized();
        const std::array axes{rotation.rotate({1.0F, 0.0F, 0.0F}) / half.x, rotation.rotate({0.0F, 1.0F, 0.0F}) / half.y, rotation.rotate({0.0F, 0.0F, 1.0F}) / half.z};
        for (std::size_t axis = 0; axis < kRowsPerBox; ++axis) {
            float* row = rows.data() + (index * kRowsPerBox + axis) * 4;
            row[0] = axes[axis].x;
            row[1] = axes[axis].y;
            row[2] = axes[axis].z;
            row[3] = -math::Vec3::dot(axes[axis], box.center);
        }
    }

    const std::array<float, 4> header{static_cast<float>(boxes.size()), 0.0F, 0.0F, 0.0F};
    material.set("water_exclusion_count", header);
    material.set("water_exclusions", rows);
}

} // namespace haylen::graphics3d
