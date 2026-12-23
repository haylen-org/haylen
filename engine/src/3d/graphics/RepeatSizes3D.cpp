#include "3d/graphics/RepeatSizes3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace haylen::graphics3d {

RepeatSizes3D::RepeatSizes3D(const MeshData3D& data) {
    if (data.uv0.empty() && data.uv1.empty()) {
        return;
    }

    const std::vector<MeshData3D::Submesh> submeshes = data.getSubmeshes();
    for (const MeshData3D::Submesh& submesh : submeshes) {
        const auto place = std::ranges::lower_bound(slots, submesh.material, {}, &Slot::material);
        if (place == slots.end() || place->material != submesh.material) {
            slots.insert(place, {.material = submesh.material});
        }
    }

    for (Slot& slot : slots) {
        slot.sizes = {measure(data, submeshes, slot.material, data.uv0), measure(data, submeshes, slot.material, data.uv1)};
    }
}

float RepeatSizes3D::find(std::uint32_t material, int set) const noexcept {
    const auto found = std::ranges::lower_bound(slots, material, {}, &Slot::material);
    if (found == slots.end() || found->material != material) {
        return std::numeric_limits<float>::infinity();
    }

    return found->sizes[set == 0 ? 0 : 1];
}

// The area of each triangle goes to the bucket of its size, so the size of a share of the whole area needs no sorting.
float RepeatSizes3D::measure(const MeshData3D& data, std::span<const MeshData3D::Submesh> submeshes, std::uint32_t material, std::span<const math::Vec2> coordinates) {
    if (coordinates.empty()) {
        return std::numeric_limits<float>::infinity();
    }

    std::array<double, kBuckets> areas{};
    double whole = 0.0;
    for (const MeshData3D::Submesh& submesh : submeshes) {
        if (submesh.material != material) {
            continue;
        }

        const std::size_t end = std::size_t{submesh.firstIndex} + submesh.indexCount;
        for (std::size_t corner = submesh.firstIndex; corner + 2 < end; corner += 3) {
            const std::uint32_t first = data.getCorner(corner);
            const std::uint32_t second = data.getCorner(corner + 1);
            const std::uint32_t third = data.getCorner(corner + 2);
            const math::Vec3 across = math::Vec3::cross(data.positions[second] - data.positions[first], data.positions[third] - data.positions[first]);
            const math::Vec2 toSecond = coordinates[second] - coordinates[first];
            const math::Vec2 toThird = coordinates[third] - coordinates[first];
            const double area = across.getLength();
            areas[findBucket(area, std::abs((toSecond.x * toThird.y) - (toSecond.y * toThird.x)))] += area;
            whole += area;
        }
    }

    double counted = 0.0;
    for (std::size_t bucket = 0; bucket + 1 < areas.size() && whole > 0.0; ++bucket) {
        counted += areas[bucket];
        if (counted >= whole * kShare) {
            return std::exp2(static_cast<float>(kSmallest + static_cast<int>(bucket) + 1) / static_cast<float>(kStepsPerLevel));
        }
    }

    return std::numeric_limits<float>::infinity();
}

std::size_t RepeatSizes3D::findBucket(double area, double textureArea) noexcept {
    if (!(textureArea > 0.0)) {
        return kBuckets - 1;
    }

    // The size is the square root of the ratio of the areas, which halves its logarithm.
    const double step = std::floor(std::log2(std::max(area / textureArea, std::numeric_limits<double>::min())) * 0.5 * kStepsPerLevel);
    return static_cast<std::size_t>(std::clamp(step - kSmallest, 0.0, static_cast<double>(kBuckets - 1)));
}

} // namespace haylen::graphics3d
