#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>

#include "3d/graphics/AirOptics3D.hpp"
#include "3d/graphics/SkyBodies3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Dims the light of the sun by the air of an atmosphere, as the lights of a world and the tables of its sky take it.
class AirOptics3DTest : public ::testing::Test {
  protected:
    // What the air of the Earth lets through from a height along a climb, from an integral of the same air in 200 thousand steps.
    struct Case {
        double height;
        double climb;
        math::Vec3 through;
    };

    AirOptics3D optics{lighting3d::Environment3D::Atmosphere{}};
};

TEST_F(AirOptics3DTest, LetsThroughWhatAFineIntegralOfTheAirLetsThrough) {
    const std::array<Case, 9> cases{{
        {0.0, 1.0, {0.94036F, 0.86762F, 0.76231F}},
        {0.0, 0.1, {0.57907F, 0.28718F, 0.08538F}},
        {0.0, 0.0, {0.10643F, 0.00958F, 0.00005F}},
        {2000.0, 1.0, {0.95418F, 0.89253F, 0.81180F}},
        {2000.0, 0.1, {0.66218F, 0.37092F, 0.15140F}},
        {2000.0, 0.0, {0.22570F, 0.03266F, 0.00061F}},
        {10000.0, 1.0, {0.97721F, 0.94243F, 0.92576F}},
        {10000.0, 0.1, {0.81744F, 0.59678F, 0.49761F}},
        {10000.0, 0.0, {0.53375F, 0.21130F, 0.06687F}},
    }};
    for (const Case& air : cases) {
        const math::Vec3 through = optics.getThrough(air.height, air.climb);
        EXPECT_NEAR(through.x, air.through.x, 2e-3F) << air.height << " " << air.climb;
        EXPECT_NEAR(through.y, air.through.y, 2e-3F) << air.height << " " << air.climb;
        EXPECT_NEAR(through.z, air.through.z, 2e-3F) << air.height << " " << air.climb;
    }
}

// The light of the sun leaves as its disk sinks behind the horizon, whole just above it and gone just below it, and an eye high up still sees a sun that already set on the ground.
TEST_F(AirOptics3DTest, LosesTheSunBehindTheHorizonOfTheEye) {
    // clang-format off
    const auto readLight = [this](double height, float angle) {
        const math::Vec3 light = optics.getArriving(height, {.toward = {std::cos(angle), std::sin(angle), 0.0F}, .edge = 0.00465F});
        return std::max({light.x, light.y, light.z});
    };
    // clang-format on
    EXPECT_NEAR(readLight(0.0, 0.005F), optics.getThrough(0.0, std::sin(0.005)).x, 1e-6F);
    EXPECT_NEAR(readLight(0.0, 0.0F), optics.getThrough(0.0, 0.0).x * 0.5F, 1e-6F);
    EXPECT_EQ(readLight(0.0, -0.005F), 0.0F);
    EXPECT_GT(readLight(10000.0, -0.03F), 0.05F);
}

} // namespace haylen::graphics3d
