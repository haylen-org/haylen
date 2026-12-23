#include "haylen/3d/graphics/Impostor3D.hpp"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <span>
#include <stdexcept>

#include "haylen/math/Color.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

MeshData3D Impostor3D::makeQuad() {
    MeshData3D data;
    data.positions = {{-0.5F, 0.0F, 0.0F}, {0.5F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.0F}, {-0.5F, 1.0F, 0.0F}};
    data.normals = {{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}};
    data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    return data;
}

MeshData3D Impostor3D::makeQuad(const math::Box3D& box) {
    MeshData3D data = makeQuad();
    data.positions = {{box.min.x, box.min.y, box.min.z}, {box.max.x, box.min.y, box.max.z}, {box.max.x, box.max.y, box.max.z}, {box.min.x, box.max.y, box.min.z}};
    return data;
}

std::uint32_t Impostor3D::addLevel(MeshData3D& data, float screenSize) {
    data.validate();
    if (data.has(MeshData3D::Semantic::Joints) || !data.morphTargets.empty()) {
        throw std::invalid_argument("An impostor shows a model at rest, so a mesh with a skin or morph targets takes none as a level of detail.");
    }

    if (!data.has(MeshData3D::Semantic::Normal) || !data.has(MeshData3D::Semantic::Uv0)) {
        throw std::invalid_argument("The level of an impostor needs a mesh with normals and texture coordinates, which its quad draws with.");
    }

    if (!data.lods.empty() && data.lods.back().submeshes.empty()) {
        throw std::invalid_argument("The last level of detail of this mesh draws nothing, so an impostor after it never shows. Add the impostor before that level.");
    }

    if (!(screenSize > 0.0F) || screenSize >= (data.lods.empty() ? 1.0F : data.lods.back().screenSize)) {
        throw std::invalid_argument("The screen size of the level of an impostor must lie above 0 and below the screen size of the level before it, and below 1.");
    }

    // A mesh without submeshes or indices means all its vertices in order, so it names both before the quad joins.
    data.submeshes = data.getSubmeshes();
    if (data.indices.empty()) {
        data.indices.resize(data.positions.size());
        std::iota(data.indices.begin(), data.indices.end(), 0U);
    }

    std::uint32_t slot = 0;
    // clang-format off
    const auto count = [&slot](std::span<const MeshData3D::Submesh> submeshes) {
        for (const MeshData3D::Submesh& submesh : submeshes) {
            slot = std::max(slot, submesh.material + 1);
        }
    };
    // clang-format on
    count(data.submeshes);
    for (const MeshData3D::Lod& lod : data.lods) {
        count(lod.submeshes);
    }

    // The corners stay inside the sphere around the mesh, so the level moves none of its bounds.
    const auto [box, sphere] = MeshData3D::computeBounds(data.positions);
    const math::Vec3 half = (box.max - box.min) * 0.5F;
    const float diagonal = half.getLength();
    const math::Vec3 reach = half * (diagonal > 0.0F ? std::min(sphere.radius / diagonal, 1.0F) : 0.0F);
    const MeshData3D quad = makeQuad({sphere.center - reach, sphere.center + reach});
    const auto firstVertex = static_cast<std::uint32_t>(data.positions.size());
    const auto firstIndex = static_cast<std::uint32_t>(data.indices.size());
    data.positions.insert(data.positions.end(), quad.positions.begin(), quad.positions.end());
    data.normals.insert(data.normals.end(), quad.normals.begin(), quad.normals.end());
    data.uv0.insert(data.uv0.end(), quad.uv0.begin(), quad.uv0.end());
    const std::size_t vertices = data.positions.size();
    if (!data.tangents.empty()) {
        data.tangents.resize(vertices, {1.0F, 0.0F, 0.0F, 1.0F});
    }

    if (!data.uv1.empty()) {
        data.uv1.resize(vertices);
    }

    if (!data.colors.empty()) {
        data.colors.resize(vertices, math::Color::white());
    }

    if (!data.barycentrics.empty()) {
        data.barycentrics.resize(vertices, {1.0F, 1.0F, 1.0F});
    }

    for (const std::uint32_t index : quad.indices) {
        data.indices.push_back(firstVertex + index);
    }

    data.lods.push_back({.screenSize = screenSize, .submeshes = {{.firstIndex = firstIndex, .indexCount = static_cast<std::uint32_t>(quad.indices.size()), .material = slot}}});
    return slot;
}

} // namespace haylen::graphics3d
