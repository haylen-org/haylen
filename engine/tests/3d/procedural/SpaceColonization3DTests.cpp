#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "haylen/3d/procedural/SpaceColonization3D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

class SpaceColonization3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<math::Vec3> scatterPoints(const math::Box3D& box, int count) {
        math::Random random(9);
        std::vector<math::Vec3> points;
        for (int point = 0; point < count; ++point) {
            points.push_back(random.inBox(box));
        }
        return points;
    }

    math::Random random{3};
};

// Wood comes near every point of a crown that stands off to the side of its root, without a gap, and stays inside the crown besides its trunk.
TEST_F(SpaceColonization3DTest, FillsTheCrownWithBranches) {
    const math::Box3D crown{{1.0F, 2.0F, -1.0F}, {3.0F, 4.0F, 1.0F}};
    const std::vector<math::Vec3> points = scatterPoints(crown, 800);
    const TreeSkeleton3D tree = SpaceColonization3D::grow({.points = points, .segmentLength = 0.1F, .influenceDistance = 0.8F, .killDistance = 0.25F}, random);

    const auto reached = std::ranges::count_if(points, [&tree](math::Vec3 point) { return std::ranges::any_of(tree.nodes, [point](const TreeSkeleton3D::Node& node) { return math::Vec3::distance(node.position, point) <= 0.25F; }); });
    EXPECT_GE(reached, 790);
    const auto outside = std::ranges::count_if(tree.nodes, [&crown](const TreeSkeleton3D::Node& node) { return !crown.expanded(0.1F).contains(node.position); });
    EXPECT_LE(outside, 25);
}

// Points that pull the wood to opposite sides end the growth instead of drawing the same segment for ever.
TEST_F(SpaceColonization3DTest, EndsWhereThePointsPullAgainstEachOther) {
    const std::vector<math::Vec3> points{{-1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.9F, 0.0F}, {0.0F, -0.9F, 0.0F}};
    const TreeSkeleton3D tree = SpaceColonization3D::grow({.points = points, .segmentLength = 0.3F, .influenceDistance = 2.0F, .killDistance = 0.3F}, random);
    EXPECT_GT(tree.nodes.size(), 1U);
    EXPECT_LT(tree.nodes.size(), 60U);
}

// With an exponent of 2 and no taper, the trunk is as thick as all of its tips together, as the wood of a real tree carries its water.
TEST_F(SpaceColonization3DTest, GivesTheTrunkTheAreaOfItsTips) {
    const TreeSkeleton3D tree = SpaceColonization3D::grow({.thickness = {.tipRadius = 0.01F, .exponent = 2.0F, .taper = 0.0F}}, random);
    std::vector<bool> grows(tree.nodes.size());
    for (const TreeSkeleton3D::Node& node : tree.nodes) {
        if (node.parent != TreeSkeleton3D::kNoParent) {
            grows[node.parent] = true;
        }
    }

    const auto tips = static_cast<float>(std::ranges::count(grows, false));
    EXPECT_GT(tips, 50.0F);
    EXPECT_NEAR(tree.nodes[0].radius, 0.01F * std::sqrt(tips), 1e-4F);
}

// The corners of this crown are finite, but its middle is not, so no point would ever stand inside it.
TEST_F(SpaceColonization3DTest, RefusesACrownWithoutAMiddle) {
    EXPECT_THROW(static_cast<void>(SpaceColonization3D::grow({.crown = {{3e38F, 3e38F, 3e38F}, {3.2e38F, 3.2e38F, 3.2e38F}}}, random)), std::invalid_argument);
}

} // namespace haylen::procedural3d
