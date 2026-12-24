#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "haylen/2d/graphics/DistanceField2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::graphics2d {

class DistanceField2DTest : public ::testing::Test {
  protected:
    // A field of one unit for every cell over a square of a hundred units, whose cells have their centers at the halves.
    [[nodiscard]] static DistanceField2D makeField() {
        return DistanceField2D({.area = {0.0F, 0.0F, 100.0F, 100.0F}, .columns = 100, .rows = 100});
    }

    [[nodiscard]] static lighting2d::Occluder2D makeSquare(math::Vec2 position, float half, bool closed) {
        return {.points = {{-half, -half}, {half, -half}, {half, half}, {-half, half}}, .closed = closed, .position = position};
    }
};

// The field holds the distance to the edge of a circle at every cell center within a tenth of a cell, negative inside it.
TEST_F(DistanceField2DTest, MeasuresTheSignedDistanceToACircle) {
    DistanceField2D field = makeField();
    const math::Circle2D circle{{50.0F, 50.0F}, 20.0F};
    const std::array circles{circle};
    field.build({.circles = circles});

    for (int row = 0; row < 100; row += 7) {
        for (int column = 0; column < 100; column += 7) {
            const math::Vec2 center{static_cast<float>(column) + 0.5F, static_cast<float>(row) + 0.5F};
            const float expected = (center - circle.center).getLength() - circle.radius;
            EXPECT_NEAR(field.getDistance(center), expected, 0.1F) << "At " << center.x << ", " << center.y << ".";
        }
    }
}

// A box and a closed occluder have an inside, while an open occluder is only its edges, so both of its sides lie outside.
TEST_F(DistanceField2DTest, MeasuresBoxesAndOccluders) {
    DistanceField2D field = makeField();
    const std::array boxes{math::Rect2D{10.0F, 10.0F, 30.0F, 20.0F}};
    const std::array occluders{makeSquare({70.5F, 30.5F}, 10.0F, true), makeSquare({50.5F, 75.5F}, 10.0F, false)};
    field.build({.occluders = occluders, .boxes = boxes});

    EXPECT_NEAR(field.getDistance({25.5F, 20.5F}), -9.5F, 0.05F);
    EXPECT_NEAR(field.getDistance({25.5F, 40.5F}), 10.5F, 0.05F);
    EXPECT_NEAR(field.getDistance({70.5F, 30.5F}), -10.0F, 0.05F);
    EXPECT_NEAR(field.getDistance({90.5F, 30.5F}), 10.0F, 0.05F);

    // The open square leaves out its left edge, so its middle lies outside and a point beyond the gap is nearest to the ends of the edges.
    EXPECT_NEAR(field.getDistance({50.5F, 75.5F}), 10.0F, 0.05F);
    EXPECT_NEAR(field.getDistance({35.5F, 75.5F}), std::sqrt(125.0F), 0.05F);
}

// A point outside the area adds its distance to the area, and the normal points away from the nearest shape.
TEST_F(DistanceField2DTest, ReachesPastItsAreaAndPointsAwayFromTheShapes) {
    DistanceField2D field = makeField();
    const std::array circles{math::Circle2D{{50.0F, 50.0F}, 20.0F}};
    field.build({.circles = circles});

    EXPECT_NEAR(field.getDistance({-10.0F, 50.0F}), field.getDistance({0.0F, 50.0F}) + 10.0F, 0.05F);

    const math::Vec2 right = field.getNormal({80.5F, 50.0F});
    EXPECT_NEAR(right.x, 1.0F, 0.01F);
    EXPECT_NEAR(right.y, 0.0F, 0.01F);
    const math::Vec2 up = field.getNormal({50.0F, 12.5F});
    EXPECT_NEAR(up.x, 0.0F, 0.01F);
    EXPECT_NEAR(up.y, -1.0F, 0.01F);
}

// The arithmetic of a script may give a point that is no number, which ends no app.
TEST_F(DistanceField2DTest, HasNoDirectionAtAPointThatIsNoNumber) {
    DistanceField2D field = makeField();
    const std::array circles{math::Circle2D{{50.0F, 50.0F}, 20.0F}};
    field.build({.circles = circles});

    EXPECT_TRUE(std::isnan(field.getDistance({std::nanf(""), 10.0F})));
    EXPECT_TRUE(field.getNormal({std::nanf(""), 10.0F}).isZero());
    EXPECT_EQ(field.getDistance({std::numeric_limits<float>::infinity(), 10.0F}), std::numeric_limits<float>::infinity());
    EXPECT_TRUE(field.getNormal({std::numeric_limits<float>::infinity(), 10.0F}).isZero());
}

// A field without shapes is far from everything and flat, and a build without shapes clears what an earlier build measured.
TEST_F(DistanceField2DTest, IsFarAndFlatWithoutShapes) {
    DistanceField2D field = makeField();
    const std::array circles{math::Circle2D{{50.0F, 50.0F}, 20.0F}};
    field.build({.circles = circles});
    field.build({});

    EXPECT_FLOAT_EQ(field.getDistance({50.5F, 50.5F}), DistanceField2D::kFar);
    EXPECT_TRUE(field.getNormal({50.5F, 50.5F}).isZero());
}

// Shapes far larger than the field, such as a planet under a small view or a floor that goes on past every screen, measure like small ones.
TEST_F(DistanceField2DTest, MeasuresShapesFarLargerThanItsArea) {
    DistanceField2D field = makeField();
    const std::array circles{math::Circle2D{{50.0F, 1.0e5F + 40.0F}, 1.0e5F}};
    field.build({.circles = circles});
    EXPECT_NEAR(field.getDistance({50.5F, 10.5F}), 29.5F, 0.2F);
    EXPECT_NEAR(field.getDistance({50.5F, 90.5F}), -50.5F, 0.2F);

    const std::array boxes{math::Rect2D{-1.0e5F, 60.0F, 2.0e5F, 1.0e5F}};
    field.build({.boxes = boxes});
    EXPECT_NEAR(field.getDistance({50.5F, 40.5F}), 19.5F, 0.05F);
    EXPECT_LT(field.getDistance({50.5F, 80.5F}), 0.0F);
}

// A field that measures its shapes again reuses its storage.
TEST_F(DistanceField2DTest, BuildsAgainWithoutAllocating) {
    DistanceField2D field = makeField();
    const std::array circles{math::Circle2D{{50.0F, 50.0F}, 20.0F}};
    const std::array occluders{makeSquare({30.0F, 30.0F}, 8.0F, true)};
    field.build({.occluders = occluders, .circles = circles});

    const test::AllocationTracker tracker;
    field.build({.occluders = occluders, .circles = circles});
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(DistanceField2DTest, RefusesAreasCountsAndShapesItCannotMeasure) {
    EXPECT_THROW(DistanceField2D({.area = {0.0F, 0.0F, 0.0F, 10.0F}}), std::invalid_argument);
    EXPECT_THROW(DistanceField2D({.area = {0.0F, 0.0F, 10.0F, 10.0F}, .columns = 1}), std::invalid_argument);
    EXPECT_THROW(DistanceField2D({.area = {0.0F, 0.0F, 10.0F, 10.0F}, .rows = DistanceField2D::kMaxSide + 1}), std::invalid_argument);

    DistanceField2D field = makeField();
    const std::array circles{math::Circle2D{{50.0F, 50.0F}, 0.0F}};
    EXPECT_THROW(field.build({.circles = circles}), std::invalid_argument);
    const std::array boxes{math::Rect2D{10.0F, 10.0F, 0.0F, 5.0F}};
    EXPECT_THROW(field.build({.boxes = boxes}), std::invalid_argument);
    const std::array occluders{lighting2d::Occluder2D{.points = {{0.0F, 0.0F}, {5.0F, 0.0F}}}};
    EXPECT_THROW(field.build({.occluders = occluders}), std::invalid_argument);
    const std::array nowhere{makeSquare({std::numeric_limits<float>::quiet_NaN(), 0.0F}, 5.0F, true)};
    EXPECT_THROW(field.build({.occluders = nowhere}), std::invalid_argument);
}

} // namespace haylen::graphics2d
