#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/3d/procedural/BuildingMesher3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::procedural3d {

class BuildingMesher3DTest : public ::testing::Test {
  protected:
    using Plan = std::vector<std::vector<math::Vec2>>;
    using Place = std::tuple<float, float, float>;

    struct Building {
        std::string_view name{};
        Plan plan{};
        BuildingMesher3D::Options options{};
    };

    static Place getPlace(const Geometry3D& geometry, std::size_t corner) {
        const math::Vec3 position = geometry.positions[geometry.indices[corner]];
        return {position.x, position.y, position.z};
    }

    // Counts the edges over the ground that no triangle on the other side shares, among the triangles from the first group to the last one.
    static std::size_t countGaps(const Geometry3D& geometry, std::size_t firstGroup, std::size_t lastGroup) {
        std::map<std::pair<Place, Place>, int> edges;
        const std::size_t end = geometry.groups[lastGroup].firstIndex + geometry.groups[lastGroup].indexCount;
        for (std::size_t corner = geometry.groups[firstGroup].firstIndex; corner < end; ++corner) {
            const Place from = getPlace(geometry, corner);
            const Place to = getPlace(geometry, corner % 3 == 2 ? corner - 2 : corner + 1);
            ++edges[{from, to}];
            --edges[{to, from}];
        }
        return static_cast<std::size_t>(std::ranges::count_if(edges, [](const auto& edge) { return edge.second > 0 && (std::get<1>(edge.first.first) != 0.0F || std::get<1>(edge.first.second) != 0.0F); }));
    }

    static std::size_t countInwardFaces(const Geometry3D& geometry) {
        std::size_t inward = 0;
        for (std::size_t corner = 0; corner < geometry.indices.size(); corner += 3) {
            const std::uint32_t first = geometry.indices[corner];
            const math::Vec3 face = math::Vec3::cross(geometry.positions[geometry.indices[corner + 1]] - geometry.positions[first], geometry.positions[geometry.indices[corner + 2]] - geometry.positions[first]);
            inward += math::Vec3::dot(face, geometry.normals[first]) <= 0.0F ? 1U : 0U;
        }
        return inward;
    }

    static float getHighest(const Geometry3D& geometry) {
        return std::ranges::max_element(geometry.positions, {}, &math::Vec3::y)->y;
    }

    const Plan house{{{0.0F, 0.0F}, {10.0F, 0.0F}, {10.0F, 6.0F}, {0.0F, 6.0F}}};
};

// A hole in a building shows as light through its walls, and a face the wrong way round as a wall that is missing.
TEST_F(BuildingMesher3DTest, ClosesEveryBuildingAndFacesItOutward) {
    using Shape = BuildingMesher3D::RoofShape;
    const Plan corner{{{0.0F, 0.0F}, {20.0F, 0.0F}, {20.0F, 8.0F}, {8.0F, 8.0F}, {8.0F, 18.0F}, {0.0F, 18.0F}}};
    const Plan court{{{0.0F, 0.0F}, {30.0F, 2.0F}, {28.0F, 26.0F}, {-3.0F, 24.0F}}, {{8.0F, 8.0F}, {20.0F, 9.0F}, {19.0F, 17.0F}, {9.0F, 18.0F}}};
    const Plan bevelled{{{100.0F, 3.0F}, {113.0F, 0.5F}, {116.0F, 4.0F}, {115.0F, 11.0F}, {101.0F, 12.0F}}};
    const Plan triangle{{{0.0F, 0.0F}, {9.0F, 1.0F}, {2.0F, 12.0F}}};
    const Plan split{{{0.0F, 0.0F}, {6.0F, 0.0F}, {12.0F, 0.0F}, {12.0F, 7.0F}, {12.0F, 9.0F}, {0.0F, 9.0F}}};
    const BuildingMesher3D::Windows windows{};
    const std::vector<Building> buildings{
        {"a flat roof", house, {.windows = windows}}, {"a corner plan", corner, {.floors = 5, .groundFloorHeight = 4.5F, .windows = windows}}, {"a courtyard", court, {.windows = BuildingMesher3D::Windows{.groundFloor = false}, .roof = {.parapetHeight = 0.0F}}}, {"windows from floor to ceiling", bevelled, {.windows = BuildingMesher3D::Windows{.size = {1.0F, 3.0F}, .sill = 0.0F}}}, {"a gable roof", house, {.windows = windows, .roof = {.shape = Shape::Gable}}}, {"a gable roof over a bevelled plan", bevelled, {.windows = windows, .roof = {.shape = Shape::Gable}}}, {"a gable roof over sides that go on straight", split, {.windows = windows, .roof = {.shape = Shape::Gable}}}, {"a hip roof", house, {.windows = windows, .roof = {.shape = Shape::Hip}}}, {"a hip roof over a bevelled plan", bevelled, {.roof = {.shape = Shape::Hip}}}, {"a hip roof over a triangle", triangle, {.roof = {.shape = Shape::Hip, .overhang = 0.0F}}},
    };
    for (const Building& building : buildings) {
        SCOPED_TRACE(building.name);
        const Geometry3D geometry = BuildingMesher3D::build(building.plan, building.options);
        const std::size_t roof = geometry.groups.size() - 1;
        const bool flat = building.options.roof.shape == Shape::Flat;
        EXPECT_EQ(geometry.groups[roof].material, 2U);
        EXPECT_EQ(countInwardFaces(geometry), 0U);
        EXPECT_EQ(countGaps(geometry, flat ? 0 : roof, roof), 0U);
    }
}

TEST_F(BuildingMesher3DTest, FillsTheFloorsWithWindows) {
    const Geometry3D geometry = BuildingMesher3D::build(house, {.floors = 2, .windows = BuildingMesher3D::Windows{}});
    ASSERT_EQ(geometry.groups.size(), 3U);
    EXPECT_EQ(geometry.groups[1].material, 1U);
    // Each floor has 4 windows on the sides of 10 meters and 2 on those of 6 meters, of two triangles each.
    EXPECT_EQ(geometry.groups[1].indexCount, 2U * 12U * 6U);
}

TEST_F(BuildingMesher3DTest, RaisesTheRidgeByThePitch) {
    const float pitch = 0.6F;
    const auto ridge = 3.0F * static_cast<float>(math::Math::tan(static_cast<double>(pitch)));
    for (const BuildingMesher3D::RoofShape shape : {BuildingMesher3D::RoofShape::Gable, BuildingMesher3D::RoofShape::Hip}) {
        const Geometry3D geometry = BuildingMesher3D::build(house, {.floors = 2, .roof = {.shape = shape, .pitch = pitch, .thickness = 0.2F}});
        EXPECT_NEAR(getHighest(geometry), 6.2F + ridge, 1.0e-3F);
    }
}

TEST_F(BuildingMesher3DTest, RefusesASlopeOverACornerPlan) {
    const Plan corner{{{0.0F, 0.0F}, {20.0F, 0.0F}, {20.0F, 8.0F}, {8.0F, 8.0F}, {8.0F, 18.0F}, {0.0F, 18.0F}}};
    EXPECT_THROW(static_cast<void>(BuildingMesher3D::build(corner, {.roof = {.shape = BuildingMesher3D::RoofShape::Hip}})), std::invalid_argument);
}

} // namespace haylen::procedural3d
