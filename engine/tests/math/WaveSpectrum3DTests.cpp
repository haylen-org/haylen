#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/WaveSpectrum3D.hpp"

namespace haylen::math {

class WaveSpectrum3DTest : public ::testing::Test {
  protected:
    // The height from trough to crest, the mean of the highest third, of a sum of waves, by the energy that each one carries.
    [[nodiscard]] static float heightOf(const GerstnerWaves3D& waves) {
        float energy = 0.0F;
        for (const GerstnerWaves3D::Wave& wave : waves.getWaves()) {
            energy += wave.amplitude * wave.amplitude * 0.5F;
        }

        return 4.0F * std::sqrt(energy);
    }
};

// A strong breeze over a hundred kilometers of water raises a sea of a few meters, a light wind over a lake a few centimeters, and an app that names the height gets it, always with nearly all of it in the long waves that floating bodies ride.
TEST_F(WaveSpectrum3DTest, RaisesTheSeaThatTheWindGivesInItsLongWaves) {
    struct Case {
        const char* name;
        WaveSpectrum3D::Options options;
        float lowest;
        float highest;
    };

    const std::vector<Case> cases{{"a strong breeze", {.windSpeed = 12.0F}, 1.8F, 3.2F}, {"a lake", {.windSpeed = 4.0F, .fetch = 1000.0F}, 0.04F, 0.15F}, {"a named height", {.height = 0.5F}, 0.499F, 0.501F}};
    for (const Case& current : cases) {
        SCOPED_TRACE(current.name);
        const WaveSpectrum3D sea(current.options);
        EXPECT_GT(sea.getHeight(), current.lowest);
        EXPECT_LT(sea.getHeight(), current.highest);
        EXPECT_NEAR(std::hypot(heightOf(sea.getWaves()), sea.getDetailHeight()), sea.getHeight(), sea.getHeight() * 0.03F);
        EXPECT_LT(sea.getDetailHeight(), sea.getHeight() * 0.25F);
        for (const GerstnerWaves3D::Wave& wave : sea.getWaves().getWaves()) {
            EXPECT_GE(wave.wavelength, sea.getDetailWavelength() * 0.999F);
        }
    }
}

// The waves of a sea without spread run with its wind, within a right angle of it.
TEST_F(WaveSpectrum3DTest, RunsWithItsWind) {
    const Vec2 wind{0.6F, -0.8F};
    const WaveSpectrum3D sea({.direction = wind, .spread = 0.0F});
    for (const GerstnerWaves3D::Wave& wave : sea.getWaves().getWaves()) {
        EXPECT_GT(Vec2::dot(wave.direction, wind), -1e-4F);
    }
}

TEST_F(WaveSpectrum3DTest, RefusesAWindThatRaisesNoSea) {
    const std::vector<WaveSpectrum3D::Options> refused{{.direction = {}}, {.windSpeed = 0.0F}, {.fetch = std::numeric_limits<float>::infinity()}, {.spread = 1.5F}, {.choppiness = -0.1F}, {.height = 0.0F}};
    for (const WaveSpectrum3D::Options& options : refused) {
        EXPECT_THROW(static_cast<void>(WaveSpectrum3D(options)), std::invalid_argument);
    }
}

} // namespace haylen::math
