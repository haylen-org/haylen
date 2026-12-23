#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

#include "haylen/3d/lighting/TimeOfDay3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// Finds the sun and the moon of the Earth where an almanac puts them.
class TimeOfDay3DTest : public ::testing::Test {
  protected:
    static constexpr float kDegree = std::numbers::pi_v<float> / 180.0F;

    // The days of the equinox of March and of the solstices of June and December.
    static constexpr float kMarch = 79.5F;
    static constexpr float kJune = 172.0F;
    static constexpr float kDecember = 355.0F;

    // The height of a body over the horizon in degrees, by the direction that its light travels along.
    [[nodiscard]] static float getHeight(math::Vec3 direction) {
        return std::asin(-direction.y) / kDegree;
    }

    [[nodiscard]] static float getAngle(math::Vec3 first, math::Vec3 second) {
        return std::acos(math::Vec3::dot(first, second)) / kDegree;
    }
};

// At noon the sun stands as far from the zenith as the place lies from the parallel over which it stands, which moves between the two tropics through the year, and in the south for a place north of it.
TEST_F(TimeOfDay3DTest, PutsTheSunOfNoonAtItsHeightOnTheDaysOfTheYear) {
    struct Case {
        float day;
        float latitude;
        float height;
        bool north;
    };

    const std::array<Case, 8> cases{{
        {kMarch, 40.0F, 50.0F, false},
        {kJune, 40.0F, 73.4F, false},
        {kDecember, 40.0F, 26.6F, false},
        {kJune, 0.0F, 66.6F, true},
        {kDecember, 0.0F, 66.6F, false},
        {kDecember, -34.6F, 78.8F, true},
        {kDecember, 70.0F, -3.4F, false},
        {kJune, 90.0F, 23.4F, false},
    }};
    for (const Case& noon : cases) {
        const math::Vec3 light = TimeOfDay3D({.hour = 12.0F, .day = noon.day, .latitude = noon.latitude * kDegree}).getSunDirection();
        EXPECT_NEAR(getHeight(light), noon.height, 0.2F) << noon.day << " " << noon.latitude;
        EXPECT_NEAR(light.x, 0.0F, 1e-3F) << noon.day << " " << noon.latitude;
        EXPECT_EQ(light.z > 0.0F, noon.north) << noon.day << " " << noon.latitude;
    }
}

// The sun rises due east at six and sets due west at eighteen on an equinox, everywhere. In June it rises at four thirty five in the north east of a place at 40 degrees. The north of the world turns all of it.
TEST_F(TimeOfDay3DTest, RisesInTheEastAtTheHourOfTheDayOfTheYear) {
    for (const float latitude : {-50.0F, 0.0F, 40.0F}) {
        EXPECT_NEAR(TimeOfDay3D({.hour = 6.0F, .day = kMarch, .latitude = latitude * kDegree}).getSunDirection().x, -1.0F, 1e-3F);
        EXPECT_NEAR(TimeOfDay3D({.hour = 18.0F, .day = kMarch, .latitude = latitude * kDegree}).getSunDirection().x, 1.0F, 1e-3F);
    }

    const math::Vec3 dawn = TimeOfDay3D({.hour = 4.578F, .day = kJune, .latitude = 40.0F * kDegree}).getSunDirection();
    EXPECT_NEAR(getHeight(dawn), 0.0F, 0.2F);
    EXPECT_LT(dawn.x, 0.0F);
    EXPECT_GT(dawn.z, 0.0F);

    const math::Vec3 turned = TimeOfDay3D({.hour = 6.0F, .day = kMarch, .latitude = 0.0F, .north = 90.0F * kDegree}).getSunDirection();
    EXPECT_NEAR(turned.z, -1.0F, 1e-3F);
}

// A new moon stands beside the sun, a moon of seven days follows the sun by a quarter of a turn, highest in the south as the sun sets, and a full moon stands across the sky from it.
TEST_F(TimeOfDay3DTest, PutsTheMoonAgainstTheSunByItsAge) {
    const auto cycle = static_cast<float>(TimeOfDay3D::kMoonCycle);
    const TimeOfDay3D young({.hour = 0.0F, .moonAge = 0.0F});
    EXPECT_NEAR(getAngle(young.getMoonDirection(), young.getSunDirection()), 5.1F, 0.1F);

    const TimeOfDay3D half({.hour = 18.0F, .day = kMarch, .latitude = 40.0F * kDegree, .moonAge = cycle * 0.25F - 0.75F});
    EXPECT_NEAR(getAngle(half.getMoonDirection(), half.getSunDirection()), 90.0F, 0.1F);
    EXPECT_NEAR(getHeight(half.getMoonDirection()), 73.4F, 0.2F);
    EXPECT_LT(half.getMoonDirection().z, 0.0F);

    const TimeOfDay3D full({.hour = 0.0F, .moonAge = cycle * 0.5F});
    EXPECT_NEAR(getAngle(full.getMoonDirection(), full.getSunDirection()), 174.9F, 0.1F);
}

// The stars turn around a pole that stands over the north as high as the latitude, and they turn with the moon.
TEST_F(TimeOfDay3DTest, TurnsTheStarsAroundThePoleOfThePlace) {
    const math::Vec3 pole = TimeOfDay3D({.hour = 3.0F, .day = 200.0F, .latitude = 40.0F * kDegree}).getStarRotation().rotate(math::Vec3::up());
    EXPECT_NEAR(math::Vec3::distance(pole, {0.0F, std::sin(40.0F * kDegree), -std::cos(40.0F * kDegree)}), 0.0F, 1e-4F);

    // clang-format off
    const auto findMoonAmongStars = [](float hour) {
        const TimeOfDay3D time({.hour = hour});
        return time.getStarRotation().getInverse().rotate(time.getMoonDirection());
    };
    // clang-format on
    EXPECT_LT(getAngle(findMoonAmongStars(20.0F), findMoonAmongStars(22.0F)), 1.5F);
}

TEST_F(TimeOfDay3DTest, RefusesAPlacePastAPoleAndNumbersThatAreNotFinite) {
    EXPECT_THROW(TimeOfDay3D({.latitude = 1.6F}), std::invalid_argument);
    EXPECT_THROW(TimeOfDay3D({.hour = std::numeric_limits<float>::infinity()}), std::invalid_argument);
}

} // namespace haylen::lighting3d
