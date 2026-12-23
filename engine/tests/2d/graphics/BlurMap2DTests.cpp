#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"

namespace haylen::graphics2d {

class BlurMap2DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1.0e-4F;

    [[nodiscard]] static BlurMap2D makeMap(std::vector<BlurMap2D::Stop> stops) {
        BlurMap2D map;
        map.setStops(stops);
        return map;
    }

    // Returns the message of what the check throws, or an empty message when it throws nothing.
    [[nodiscard]] static std::string getProblem(const BlurMap2D& map) {
        try {
            map.check();
            return {};
        } catch (const std::invalid_argument& error) {
            return error.what();
        }
    }
};

// The radius eases between two stops, holds past the first and the last one, and steps where two stops share an offset.
TEST_F(BlurMap2DTest, EasesTheRadiusBetweenItsStops) {
    const BlurMap2D map = makeMap({{0.2F, 0.0F}, {0.6F, 16.0F}, {0.6F, 4.0F}, {1.0F, 8.0F}});
    EXPECT_FLOAT_EQ(map.getRadius(0.0F), 0.0F);
    EXPECT_NEAR(map.getRadius(0.4F), 8.0F, kTolerance);
    EXPECT_LT(map.getRadius(0.3F), 4.0F);
    EXPECT_NEAR(map.getRadius(0.61F), 4.0F, 0.02F);
    EXPECT_FLOAT_EQ(map.getRadius(1.0F), 8.0F);
    EXPECT_FLOAT_EQ(map.getRadius(2.0F), 8.0F);
    EXPECT_FLOAT_EQ(map.getLargestRadius(), 16.0F);
    EXPECT_FALSE(makeMap({{0.0F, 0.0F}, {1.0F, 0.0F}}).blurs());
}

// A diagonal line keeps its positions along the line itself on an area that is not square, so a point beside the line shares the position of its foot on it.
TEST_F(BlurMap2DTest, MeasuresPositionsAlongALineAndOutFromACenter) {
    BlurMap2D map = makeMap({{0.0F, 0.0F}, {1.0F, 10.0F}});
    map.from = {0.0F, 0.0F};
    map.to = {1.0F, 1.0F};
    const math::Vec2 size{200.0F, 100.0F};
    EXPECT_NEAR(map.getPosition({0.0F, 0.0F}, size), 0.0F, kTolerance);
    EXPECT_NEAR(map.getPosition({0.5F, 0.5F}, size), 0.5F, kTolerance);
    EXPECT_NEAR(map.getPosition({1.0F, 1.0F}, size), 1.0F, kTolerance);
    EXPECT_NEAR(map.getPosition({1.0F, 0.0F}, size), 0.8F, kTolerance);

    map.kind = BlurMap2D::Kind::Radial;
    map.reach = {0.5F, 0.25F};
    EXPECT_NEAR(map.getPosition({0.5F, 0.5F}, size), 0.0F, kTolerance);
    EXPECT_NEAR(map.getPosition({1.0F, 0.5F}, size), 1.0F, kTolerance);
    EXPECT_NEAR(map.getPosition({0.5F, 0.75F}, size), 1.0F, kTolerance);
}

TEST_F(BlurMap2DTest, RejectsMapsThatDescribeNoBlur) {
    EXPECT_EQ(getProblem({}), "A progressive blur needs from 1 to 8 stops.");
    EXPECT_THROW(static_cast<void>(makeMap(std::vector<BlurMap2D::Stop>(9))), std::invalid_argument);
    EXPECT_EQ(getProblem(makeMap({{0.5F, 1.0F}, {0.4F, 2.0F}})), "The stops of a progressive blur need offsets from 0 to 1 in order.");
    EXPECT_EQ(getProblem(makeMap({{0.5F, -1.0F}})), "The stops of a progressive blur need radii of zero or more.");

    BlurMap2D line = makeMap({{0.0F, 1.0F}});
    line.to = line.from;
    EXPECT_EQ(getProblem(line), "A linear blur needs two different points, one where it starts and one where it ends.");

    BlurMap2D radial = makeMap({{0.0F, 1.0F}});
    radial.kind = BlurMap2D::Kind::Radial;
    radial.reach = {0.5F, 0.0F};
    EXPECT_EQ(getProblem(radial), "A radial blur needs a center and a reach above 0.");

    BlurMap2D placed = makeMap({{0.0F, 1.0F}});
    placed.area = math::Rect2D{0.0F, 0.0F, 0.0F, 10.0F};
    EXPECT_EQ(getProblem(placed), "The area of a progressive blur needs a width and a height above 0.");
    EXPECT_EQ(getProblem(makeMap({{0.0F, 1.0F}})), "");
}

// A filter keeps the map of its blur beside the radius of its plain blurs.
TEST_F(BlurMap2DTest, FoldsIntoAFilter) {
    const BlurMap2D map = makeMap({{0.0F, 0.0F}, {1.0F, 12.0F}});
    const Filter2D filter = Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Blur, .amount = 3.0F}, Filter2D::Function{.kind = Filter2D::Kind::Blur, .map = map}});
    ASSERT_TRUE(filter.blurMap.has_value());
    EXPECT_EQ(*filter.blurMap, map);
    EXPECT_FLOAT_EQ(filter.blur, 3.0F);
    EXPECT_FALSE(filter.isEmpty());
    EXPECT_THROW(static_cast<void>(Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Blur, .map = map}, Filter2D::Function{.kind = Filter2D::Kind::Blur, .map = map}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Filter2D::fold(std::array{Filter2D::Function{.kind = Filter2D::Kind::Sepia, .map = map}})), std::invalid_argument);
}

} // namespace haylen::graphics2d
