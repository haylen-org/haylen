#include "3d/graphics/PointPlanner3D.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Plans what the views of the scan of a floor of 40 meters draw.
class PointPlanner3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<math::Vec3> scanFloor() {
        math::Random random(11);
        std::vector<math::Vec3> points(kPoints);
        std::ranges::generate(points, [&random] { return math::Vec3{random.range(-20.0F, 20.0F), 0.0F, random.range(-20.0F, 20.0F)}; });
        return points;
    }

    // A person who stands on the floor, so far from its middle, and looks along it.
    [[nodiscard]] static PointPlanner3D::Sight lookFrom(float distance) {
        const math::Mat4 projection = math::Mat4::perspective({.aspect = kView.x / kView.y, .farPlane = 1000.0F, .reversedDepth = false});
        return {.clip = projection * math::Mat4::lookAt({0.0F, 1.7F, distance}, {0.0F, 0.0F, distance - 20.0F}, math::Vec3::up()), .height = kView.y};
    }

    [[nodiscard]] static std::size_t countPoints(const PointOctree3D& octree, std::span<const PointPlanner3D::Pick> picks) {
        std::size_t count = 0;
        for (const PointPlanner3D::Pick& pick : picks) {
            count += octree.getNodes()[pick.node].count;
        }

        return count;
    }

    static constexpr std::size_t kPoints = 200000;
    static constexpr math::Vec2 kView{800.0F, 600.0F};
    static constexpr float kSpacing = 8.0F;
    static constexpr std::size_t kNoLimit = 1000000000;
    const std::vector<math::Vec3> points = scanFloor();
    const PointOctree3D::Build made = PointOctree3D::build(points);
    const std::array<PointPlanner3D::Sight, 1> sights{lookFrom(20.0F)};
    const std::array<PointPlanner3D::Sight, 1> middle{lookFrom(0.0F)};
    PointPlanner3D planner;
    std::vector<PointPlanner3D::Pick> picks;
};

// Every point of the cloud inside the view has a point that draws within the diagonal of a cell of the widest gap, so no hole shows where nodes of two levels meet, while the view leaves most of the cloud out.
TEST_F(PointPlanner3DTest, LeavesNoGapWiderThanTheCloudAsksFor) {
    const std::array clouds{PointPlanner3D::Cloud{.octree = &made.octree, .sights = sights, .pixelSpacing = kSpacing}};
    planner.plan(clouds, {.points = kNoLimit, .blocks = kNoLimit}, picks);
    EXPECT_LT(countPoints(made.octree, picks), kPoints / 2);

    // clang-format off
    const auto project = [this](math::Vec3 point) {
        const math::Vec4 clip = sights[0].clip * math::Vec4::fromVec3(point, 1.0F);
        return math::Vec3{clip.x / clip.w * kView.x * 0.5F, clip.y / clip.w * kView.y * 0.5F, clip.w};
    };
    // clang-format on
    std::vector<math::Vec3> shown;
    for (const PointPlanner3D::Pick& pick : picks) {
        const PointOctree3D::Node& node = made.octree.getNodes()[pick.node];
        for (std::size_t place = node.firstPoint; place < std::size_t{node.firstPoint} + node.count; ++place) {
            shown.push_back(project(points[made.order[place]]));
        }
    }

    constexpr float kFarthest = kSpacing * 1.8F;
    std::size_t checked = 0;
    for (std::size_t index = 0; index < points.size(); index += 211) {
        const math::Vec3 place = project(points[index]);
        if (place.z < 1.0F || std::abs(place.x) > kView.x * 0.5F || std::abs(place.y) > kView.y * 0.5F) {
            continue;
        }

        ++checked;
        ASSERT_TRUE(std::ranges::any_of(shown, [place](math::Vec3 other) { return math::Vec2{other.x - place.x, other.y - place.y}.getLength() <= kFarthest; }));
    }

    EXPECT_GT(checked, 200U);
}

// Two clouds that ask for more than the app allows share its count, and each of them shows.
TEST_F(PointPlanner3DTest, KeepsTheCloudsWithinTheirSharedCount) {
    const PointPlanner3D::Cloud cloud{.octree = &made.octree, .sights = sights, .pixelSpacing = 0.5F};
    const std::array clouds{cloud, cloud};
    constexpr std::size_t kShared = 40000;
    planner.plan(clouds, {.points = kShared, .blocks = kNoLimit}, picks);
    const std::size_t count = countPoints(made.octree, picks);
    EXPECT_LE(count, kShared);
    EXPECT_GT(count, kShared - PointOctree3D::kMaxNodePoints);
    for (const std::uint32_t index : {0U, 1U}) {
        EXPECT_TRUE(std::ranges::any_of(picks, [index](const PointPlanner3D::Pick& pick) { return pick.cloud == index; }));
    }
}

// The cloud around a person takes no point more before the one that lies beside it shows.
TEST_F(PointPlanner3DTest, ShowsEveryCloudBeforeItRefinesOne) {
    const std::array clouds{PointPlanner3D::Cloud{.octree = &made.octree, .sights = middle, .pixelSpacing = 0.5F}, PointPlanner3D::Cloud{.octree = &made.octree, .sights = sights, .pixelSpacing = 0.5F}};
    planner.plan(clouds, {.points = std::size_t{2} * made.octree.getNodes().front().count, .blocks = kNoLimit}, picks);
    ASSERT_EQ(picks.size(), 2U);
    EXPECT_NE(picks[0].cloud, picks[1].cloud);
}

// A person in the middle of a cloud that casts shadows has most of it behind the view, and the points that the app allows still go to what the person sees before the rest casts its shadows.
TEST_F(PointPlanner3DTest, GivesTheViewMostOfThePointsOfACloudThatCastsShadows) {
    const std::array clouds{PointPlanner3D::Cloud{.octree = &made.octree, .sights = middle, .pixelSpacing = 0.5F, .castsShadows = true}};
    const math::Frustum3D view = math::Frustum3D::fromMatrix(middle[0].clip, math::Mat4::DepthRange::ZeroToOne);
    // clang-format off
    const auto isHidden = [&](const PointPlanner3D::Pick& pick) {
        const PointOctree3D::Node& node = made.octree.getNodes()[pick.node];
        return view.classify({node.corner, node.corner + math::Vec3{node.size, node.size, node.size}}) == math::Frustum3D::Containment::Outside;
    };
    // clang-format on
    planner.plan(clouds, {.points = kNoLimit, .blocks = kNoLimit}, picks);
    EXPECT_TRUE(std::ranges::any_of(picks, isHidden));

    planner.plan(clouds, {.points = 80000, .blocks = kNoLimit}, picks);
    const std::size_t all = countPoints(made.octree, picks);
    std::erase_if(picks, isHidden);
    EXPECT_GT(countPoints(made.octree, picks), all / 2);
}

} // namespace haylen::graphics3d
