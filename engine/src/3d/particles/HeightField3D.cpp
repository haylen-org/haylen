#include "haylen/3d/particles/HeightField3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace haylen::particles3d {

HeightField3D::HeightField3D(physics3d::CollisionShape3D::HeightField value) : field(std::move(value)) {
    physics3d::CollisionShape3D::checkHeightField(field);
    if (field.holes.empty()) {
        return;
    }

    open.resize(field.heights.size());
    for (const std::uint32_t hole : field.holes) {
        open[hole] = 1;
    }
}

void HeightField3D::setOffset(math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The offset of a height field must be a vector of three finite numbers.");
    }

    field.offset = value;
}

math::Vec3 HeightField3D::getSample(int column, int row) const noexcept {
    const std::size_t sample = static_cast<std::size_t>(row) * static_cast<std::size_t>(field.sampleCount) + static_cast<std::size_t>(column);
    return field.offset + field.scale * math::Vec3{static_cast<float>(column), field.heights[sample], static_cast<float>(row)};
}

bool HeightField3D::isHole(int column, int row) const noexcept {
    return !open.empty() && open[static_cast<std::size_t>(row) * static_cast<std::size_t>(field.sampleCount) + static_cast<std::size_t>(column)] != 0;
}

// Two triangles share the diagonal of each cell from its first corner to the opposite one.
std::optional<HeightField3D::Ground> HeightField3D::findGround(math::Vec3 point) const noexcept {
    const float across = (point.x - field.offset.x) / field.scale.x;
    const float along = (point.z - field.offset.z) / field.scale.z;
    const auto last = static_cast<float>(field.sampleCount - 1);
    if (!(across >= 0.0F && across <= last && along >= 0.0F && along <= last)) {
        return std::nullopt;
    }

    const int column = std::min(static_cast<int>(across), field.sampleCount - 2);
    const int row = std::min(static_cast<int>(along), field.sampleCount - 2);
    const float alongX = across - static_cast<float>(column);
    const float alongZ = along - static_cast<float>(row);
    const bool nearX = alongX >= alongZ;
    const int middleColumn = nearX ? column + 1 : column;
    const int middleRow = nearX ? row : row + 1;
    if (isHole(column, row) || isHole(middleColumn, middleRow) || isHole(column + 1, row + 1)) {
        return std::nullopt;
    }

    const math::Vec3 corner = getSample(column, row);
    const math::Vec3 middle = getSample(middleColumn, middleRow) - corner;
    const math::Vec3 opposite = getSample(column + 1, row + 1) - corner;
    const math::Vec3 face = nearX ? math::Vec3::cross(opposite, middle) : math::Vec3::cross(middle, opposite);
    const math::Vec3 normal = face / face.getLength();
    const math::Vec3 from = point - corner;
    return Ground{.height = corner.y - (normal.x * from.x + normal.z * from.z) / normal.y, .normal = normal};
}

} // namespace haylen::particles3d
