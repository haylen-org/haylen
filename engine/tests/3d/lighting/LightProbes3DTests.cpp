#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

class LightProbes3DTest : public ::testing::Test {
  protected:
    static constexpr std::array<int, 3> kCounts{3, 2, 4};

    // A grid whose every probe holds its own place in the grid, from 0 to 1 along each axis, in the color of each harmonic.
    [[nodiscard]] static LightProbes3D::Options makePlaces() {
        LightProbes3D::Options options{.counts = kCounts};
        for (std::size_t index = 0; index < static_cast<std::size_t>(kCounts[0] * kCounts[1] * kCounts[2]); ++index) {
            const math::Vec3 place = LightProbeGrid3D::getProbeOffset(kCounts, {1.0F, 1.0F, 1.0F}, index) + math::Vec3{0.5F, 0.5F, 0.5F};
            options.harmonics.emplace_back().colors.fill(place);
        }

        return options;
    }
};

// The light between the probes of a grid runs evenly from each one to the next along every axis, in the same places where the grid stands its probes, and a place outside takes the light of the nearest side, so no place ever holds more or less than the probes around it.
TEST_F(LightProbes3DTest, BlendsTheLightOfTheProbesAroundAPlace) {
    const LightProbes3D probes(makePlaces());
    for (const math::Vec3 place : {math::Vec3{0.0F, 0.0F, 0.0F}, math::Vec3{1.0F, 1.0F, 1.0F}, math::Vec3{0.5F, 0.0F, 1.0F / 3.0F}, math::Vec3{0.3F, 0.7F, 0.9F}}) {
        for (const math::Vec3 color : probes.sample(place).colors) {
            EXPECT_NEAR(math::Vec3::distance(color, place), 0.0F, 1e-5F);
        }
    }

    EXPECT_NEAR(math::Vec3::distance(probes.sample({-2.0F, 0.5F, 7.0F}).colors[0], {0.0F, 0.5F, 1.0F}), 0.0F, 1e-5F);
}

// A probe that weighs nothing, such as one inside a wall, gives nothing to the places beside it, which take the light of the others whole, and a place among such probes alone is dark.
TEST_F(LightProbes3DTest, LeavesOutTheProbesThatWeighNothing) {
    LightProbes3D::Options options = makePlaces();
    options.harmonics[0].colors.fill({100.0F, 100.0F, 100.0F});
    options.weights.assign(options.harmonics.size(), 1.0F);
    options.weights[0] = 0.0F;
    const math::Vec3 beside = LightProbes3D(options).sample({0.25F, 0.0F, 0.0F}).colors[0];
    EXPECT_NEAR(math::Vec3::distance(beside, {0.5F, 0.0F, 0.0F}), 0.0F, 1e-5F);

    options.weights.assign(options.harmonics.size(), 0.0F);
    EXPECT_EQ(LightProbes3D(std::move(options)).sample({0.4F, 0.4F, 0.4F}), LightHarmonics3D{});
}

TEST_F(LightProbes3DTest, RefusesProbesThatDoNotFillTheirGrid) {
    // clang-format off
    const auto refuses = [](void (*change)(LightProbes3D::Options&)) {
        LightProbes3D::Options options = makePlaces();
        change(options);
        EXPECT_THROW(static_cast<void>(LightProbes3D(std::move(options))), std::invalid_argument);
    };
    // clang-format on
    refuses([](LightProbes3D::Options& options) { options.harmonics.pop_back(); });
    refuses([](LightProbes3D::Options& options) { options.weights = {1.0F}; });
    refuses([](LightProbes3D::Options& options) { options.weights.assign(options.harmonics.size(), 1.5F); });
    refuses([](LightProbes3D::Options& options) { options.harmonics[3].colors[2].x = std::numeric_limits<float>::infinity(); });
    refuses([](LightProbes3D::Options& options) { options.counts = {1, 6, 4}; });
    EXPECT_THROW(LightProbes3D::checkCounts({64, 64, 5}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(LightProbes3D::readCounts({2.5F, 2.0F, 2.0F})), std::invalid_argument);
}

// A place without a number, such as one that an app divided by a size of 0, reads no probe outside the grid.
TEST_F(LightProbes3DTest, RefusesAPlaceThatIsNotFinite) {
    EXPECT_THROW(static_cast<void>(LightProbes3D(makePlaces()).sample({0.5F, std::numeric_limits<float>::quiet_NaN(), 0.5F})), std::invalid_argument);
}

} // namespace haylen::lighting3d
