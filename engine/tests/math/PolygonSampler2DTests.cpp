#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

#include "haylen/math/PolygonSampler2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::math {

TEST(PolygonSampler2DTest, SpreadsRandomPointsEvenlyAroundTheHoles) {
    // A square with a square hole in its right half: points must avoid the hole and fill both halves evenly.
    const std::vector<std::vector<Vec2>> shape{
        {{0.0F, 0.0F}, {200.0F, 0.0F}, {200.0F, 100.0F}, {0.0F, 100.0F}},
        {{120.0F, 20.0F}, {120.0F, 80.0F}, {180.0F, 80.0F}, {180.0F, 20.0F}},
    };
    const PolygonSampler2D sampler(shape);
    EXPECT_NEAR(sampler.getArea(), 20000.0F - 3600.0F, 1.0F);
    EXPECT_FLOAT_EQ(sampler.getBounds().width, 200.0F);
    EXPECT_FALSE(sampler.contains({150.0F, 50.0F}));

    Random random(8);
    int left = 0;
    for (int sample = 0; sample < 20000; ++sample) {
        const Vec2 point = sampler.getRandomPoint(random);
        ASSERT_TRUE(sampler.contains(point));
        left += point.x < 100.0F ? 1 : 0;
    }

    EXPECT_NEAR(static_cast<float>(left) / 20000.0F, 10000.0F / 16400.0F, 0.02F);
    EXPECT_THROW(static_cast<void>(PolygonSampler2D(std::vector<std::vector<Vec2>>{{{0.0F, 0.0F}, {1.0F, 1.0F}, {2.0F, 2.0F}}})), std::invalid_argument);
}

} // namespace haylen::math
