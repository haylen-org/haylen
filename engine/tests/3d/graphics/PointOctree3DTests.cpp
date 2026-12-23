#include "3d/graphics/PointOctree3D.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Builds the octree of the scan of a hill of 100 meters, whose points are four times as dense in the corner where the scanner stood, with a mast above it.
class PointOctree3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<math::Vec3> scanHill() {
        math::Random random(7);
        std::vector<math::Vec3> points;
        for (std::size_t index = 0; index < kHillPoints; ++index) {
            const float reach = index % 2 == 0 ? 25.0F : 100.0F;
            const float x = random.range(0.0F, reach);
            const float z = random.range(0.0F, reach);
            points.push_back({x, std::sin(x * 0.1F) * std::cos(z * 0.07F) * 5.0F, z});
        }

        for (std::size_t index = 0; index < kMastPoints; ++index) {
            points.push_back({60.0F, random.range(5.0F, 40.0F), 60.0F});
        }

        return points;
    }

    [[nodiscard]] static PointOctree3D readTable(const std::vector<std::uint8_t>& table, std::size_t points) {
        return PointOctree3D::read(table, points, {}, 1.0F, "scan.glb");
    }

    static constexpr std::size_t kHillPoints = 80000;
    static constexpr std::size_t kMastPoints = 500;
};

// Each point of the cloud draws once, in a node whose cube holds it.
TEST_F(PointOctree3DTest, KeepsEveryPointInOneNode) {
    const std::vector<math::Vec3> points = scanHill();
    const PointOctree3D::Build made = PointOctree3D::build(points);
    std::vector<std::uint32_t> sorted = made.order;
    std::ranges::sort(sorted);
    std::vector<std::uint32_t> every(points.size());
    std::iota(every.begin(), every.end(), 0U);
    EXPECT_EQ(sorted, every);

    for (const PointOctree3D::Node& node : made.octree.getNodes()) {
        ASSERT_LE(node.count, PointOctree3D::kMaxNodePoints);
        const math::Vec3 middle = node.corner + math::Vec3{node.size, node.size, node.size} * 0.5F;
        for (std::size_t place = node.firstPoint; place < std::size_t{node.firstPoint} + node.count; ++place) {
            const math::Vec3 away = points[made.order[place]] - middle;
            ASSERT_LE(std::max({std::abs(away.x), std::abs(away.y), std::abs(away.z)}), node.size * 0.5F + 1e-4F);
        }
    }
}

// A view that stops at any node still shows a point beside every point below that node, no farther than a cell of the spacing of the node, so the cloud has no hole where its nodes of two levels meet.
TEST_F(PointOctree3DTest, LeavesNoHoleBetweenItsLevels) {
    const std::vector<math::Vec3> points = scanHill();
    const PointOctree3D::Build made = PointOctree3D::build(points);
    const auto nodes = made.octree.getNodes();
    ASSERT_GT(nodes.size(), 8U);
    std::vector<std::size_t> parents(nodes.size(), 0);
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const int children = std::popcount(nodes[index].children);
        for (int child = 0; child < children; ++child) {
            parents[nodes[index].firstChild + static_cast<std::size_t>(child)] = index;
        }
    }

    for (std::size_t index = 1; index < nodes.size(); ++index) {
        const PointOctree3D::Node& parent = nodes[parents[index]];
        const std::span<const std::uint32_t> shown = std::span(made.order).subspan(parent.firstPoint, parent.count);
        const float farthest = made.octree.getSpacing(parent) * std::sqrt(3.0F) + 1e-3F;
        EXPECT_LE(made.octree.getSpacing(nodes[index]), made.octree.getSpacing(parent));
        for (std::size_t place = nodes[index].firstPoint; place < std::size_t{nodes[index].firstPoint} + nodes[index].count; place += 37) {
            const math::Vec3 hidden = points[made.order[place]];
            ASSERT_TRUE(std::ranges::any_of(shown, [&](std::uint32_t point) { return (points[point] - hidden).getLength() <= farthest; }));
        }
    }
}

// A scanner that measured one place many times gives one point there, whatever their count, and never a node without a size.
TEST_F(PointOctree3DTest, CountsPointsOfOnePlaceOnce) {
    const std::vector<math::Vec3> points(PointOctree3D::kMaxNodePoints * 2, {3.0F, 4.0F, 5.0F});
    const PointOctree3D::Build made = PointOctree3D::build(points);
    ASSERT_EQ(made.octree.getNodes().size(), 1U);
    EXPECT_EQ(made.octree.getPointCount(), 1U);
    EXPECT_GT(made.octree.getNodes().front().size, 0.0F);
}

TEST_F(PointOctree3DTest, ReadsTheTableItWrites) {
    const PointOctree3D built = PointOctree3D::build(scanHill()).octree;
    const PointOctree3D::Node& root = built.getNodes().front();
    const PointOctree3D read = PointOctree3D::read(built.write(), built.getPointCount(), root.corner, root.size, "scan.glb");
    ASSERT_EQ(read.getNodes().size(), built.getNodes().size());
    EXPECT_EQ(read.write(), built.write());
    const PointOctree3D::Node& last = read.getNodes().back();
    EXPECT_EQ(last.firstPoint, built.getNodes().back().firstPoint);
    EXPECT_EQ(last.corner, built.getNodes().back().corner);
}

// A table that names more nodes or points than it has, or fewer, would send a view past the end of the cloud, so none of them reads.
TEST_F(PointOctree3DTest, RefusesATableThatNoOctreeWrites) {
    using Table = std::vector<std::uint8_t>;
    ASSERT_NO_THROW(static_cast<void>(readTable({1, 2, 5, 0, 0, 3, 4, 0}, 9)));
    const std::array<std::pair<std::string_view, Table>, 10> cases{{
        {"no node", {}},
        {"a node cut short", {1, 2, 5, 0, 0, 3, 4}},
        {"a child that the table lacks", {3, 2, 5, 0, 0, 3, 4, 0}},
        {"a node that no other one names", {0, 2, 5, 0, 0, 3, 4, 0}},
        {"a node without points", {1, 2, 9, 0, 0, 3, 0, 0}},
        {"more points than the cloud", {1, 2, 5, 0, 0, 3, 5, 0}},
        {"fewer points than the cloud", {1, 2, 5, 0, 0, 3, 3, 0}},
        {"more points than a node takes", {1, 2, 5, 0, 0, 3, 4, 0x20}},
        {"a wider spacing than its parent", {1, 2, 5, 0, 0, 1, 4, 0}},
        {"a finer spacing than the finest grid", {1, 2, 5, 0, 0, 22, 4, 0}},
    }};
    for (const auto& [name, table] : cases) {
        EXPECT_THROW(static_cast<void>(readTable(table, 9)), std::runtime_error) << name;
    }

    Table chain;
    for (int depth = 0; depth <= PointOctree3D::kMaxDepth + 1; ++depth) {
        const std::uint8_t children = depth <= PointOctree3D::kMaxDepth ? 1 : 0;
        chain.insert(chain.end(), {children, PointOctree3D::kMaxLevel, 1, 0});
    }

    EXPECT_THROW(static_cast<void>(readTable(chain, chain.size() / PointOctree3D::kNodeBytes)), std::runtime_error);
}

} // namespace haylen::graphics3d
