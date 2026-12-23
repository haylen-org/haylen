#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

// The vertices and triangles that the generators of 3D build, in meters: a normal for every position, texture coordinates and linear colors where the generator has them, and three indices for each triangle, whose front face runs counter-clockwise. Groups split the indices into ranges, each drawn with one material, and a geometry without groups draws with one. The 3D renderer takes it through `graphics3d::MeshData3D::fromGeometry`, while the colliders of 3D physics and the navigation meshes read the positions and the indices as they are.
struct Geometry3D {
    struct Group {
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
        std::uint32_t material = 0;

        friend bool operator==(const Group&, const Group&) = default;
    };

    std::vector<math::Vec3> positions{};
    std::vector<math::Vec3> normals{};
    std::vector<math::Vec2> uvs{};
    std::vector<math::Color> colors{};
    std::vector<std::uint32_t> indices{};
    std::vector<Group> groups{};

    [[nodiscard]] bool isEmpty() const noexcept {
        return indices.empty();
    }

    // Adds a triangle between three vertices, besides one whose vertices share a place, which has no area.
    void addTriangle(const std::array<std::uint32_t, 3>& vertices);

    // Makes a group of a material of the triangles added since the last group, or nothing without any.
    void closeGroup(std::uint32_t material);

    // Gives every vertex whose normal is zero the mean normal of its triangles, weighted by their areas, or up where the triangles have no area.
    void completeNormals();

    friend bool operator==(const Geometry3D&, const Geometry3D&) = default;
};

} // namespace haylen::procedural3d
