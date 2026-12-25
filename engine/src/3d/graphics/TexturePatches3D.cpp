#include "3d/graphics/TexturePatches3D.hpp"

#include <algorithm>

#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

TexturePatches3D::TexturePatches3D(const MeshData3D& data) {
    if (data.uv0.empty() && data.uv1.empty()) {
        return;
    }

    std::vector<MeshData3D::Submesh> submeshes = data.getSubmeshes();
    std::ranges::stable_sort(submeshes, {}, &MeshData3D::Submesh::material);
    for (const MeshData3D::Submesh& submesh : submeshes) {
        if (slots.empty() || slots.back().material != submesh.material) {
            slots.push_back({.material = submesh.material, .first = patches.size()});
        }

        const std::size_t triangles = submesh.indexCount / 3;
        const std::size_t each = std::max(kTriangles, (triangles + kMostPatches - 1) / kMostPatches);
        for (std::size_t triangle = 0; triangle < triangles; triangle += each) {
            const std::size_t first = submesh.firstIndex + triangle * 3;
            patches.push_back(measure(data, first, first + std::min(each, triangles - triangle) * 3));
        }

        slots.back().count = patches.size() - slots.back().first;
    }
}

std::span<const TexturePatch3D> TexturePatches3D::find(std::uint32_t material) const noexcept {
    const auto found = std::ranges::lower_bound(slots, material, {}, &Slot::material);
    if (found == slots.end() || found->material != material) {
        return {};
    }

    return std::span(patches).subspan(found->first, found->count);
}

TexturePatch3D TexturePatches3D::measure(const MeshData3D& data, std::size_t first, std::size_t end) {
    math::Vec3 least = data.positions[data.getCorner(first)];
    math::Vec3 most = least;
    for (std::size_t corner = first; corner < end; ++corner) {
        const math::Vec3& position = data.positions[data.getCorner(corner)];
        least = {std::min(least.x, position.x), std::min(least.y, position.y), std::min(least.z, position.z)};
        most = {std::max(most.x, position.x), std::max(most.y, position.y), std::max(most.z, position.z)};
    }

    TexturePatch3D patch{.sphere = {.center = (least + most) * 0.5F}};
    for (std::size_t corner = first; corner < end; ++corner) {
        patch.sphere.radius = std::max(patch.sphere.radius, math::Vec3::distance(patch.sphere.center, data.positions[data.getCorner(corner)]));
    }

    patch.coordinates = {measureCoordinates(data, data.uv0, first, end), measureCoordinates(data, data.uv1, first, end)};
    return patch;
}

math::Rect2D TexturePatches3D::measureCoordinates(const MeshData3D& data, std::span<const math::Vec2> coordinates, std::size_t first, std::size_t end) {
    if (coordinates.empty()) {
        return {};
    }

    math::Vec2 least = coordinates[data.getCorner(first)];
    math::Vec2 most = least;
    for (std::size_t corner = first; corner < end; ++corner) {
        const math::Vec2& place = coordinates[data.getCorner(corner)];
        least = {std::min(least.x, place.x), std::min(least.y, place.y)};
        most = {std::max(most.x, place.x), std::max(most.y, place.y)};
    }

    return math::Rect2D::fromMinMax(least, most);
}

} // namespace haylen::graphics3d
