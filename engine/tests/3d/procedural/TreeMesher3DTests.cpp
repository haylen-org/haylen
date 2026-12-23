#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/3d/procedural/SpaceColonization3D.hpp"
#include "haylen/3d/procedural/TreeMesher3D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

class TreeMesher3DTest : public ::testing::Test {
  protected:
    math::Random random{4};
};

// The faces of the bark and the leaves look the way of their normals, so culling keeps the outside, and the leaves are a group of their own for their material.
TEST_F(TreeMesher3DTest, WrapsTheWoodInBarkAndLeavesThatFaceOutward) {
    const TreeSkeleton3D tree = SpaceColonization3D::grow({}, random);
    const Geometry3D geometry = TreeMesher3D::build(tree, {.leaves = TreeMesher3D::Leaves{}}, random);
    ASSERT_EQ(geometry.groups.size(), 2U);
    EXPECT_EQ(geometry.groups[0].material, 0U);
    EXPECT_EQ(geometry.groups[1].material, 1U);
    EXPECT_EQ(geometry.groups[0].indexCount + geometry.groups[1].indexCount, geometry.indices.size());

    std::size_t inward = 0;
    for (std::size_t corner = 0; corner < geometry.indices.size(); corner += 3) {
        const std::uint32_t first = geometry.indices[corner];
        const std::uint32_t second = geometry.indices[corner + 1];
        const std::uint32_t third = geometry.indices[corner + 2];
        const math::Vec3 face = math::Vec3::cross(geometry.positions[second] - geometry.positions[first], geometry.positions[third] - geometry.positions[first]);
        const math::Vec3 normal = geometry.normals[first] + geometry.normals[second] + geometry.normals[third];
        inward += math::Vec3::dot(face, normal) <= 0.0F ? 1U : 0U;
    }
    EXPECT_EQ(inward, 0U);
}

} // namespace haylen::procedural3d
