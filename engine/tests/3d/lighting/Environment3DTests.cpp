#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

#include "haylen/3d/lighting/Environment3D.hpp"

namespace haylen::lighting3d {

// Makes environments and changes their options, which every copy of one environment shares.
class Environment3DTest : public ::testing::Test {};

TEST_F(Environment3DTest, SharesItsOptionsBetweenCopiesAndCountsItsChanges) {
    const Environment3D environment = Environment3D::create({.sky = Environment3D::Sky::Studio});
    Environment3D copy = environment;
    const Environment3D other = Environment3D::create({});
    EXPECT_EQ(copy, environment);
    EXPECT_NE(other, environment);
    EXPECT_NE(other.getId(), environment.getId());

    const std::uint32_t version = environment.getVersion();
    Environment3D::Options options = copy.getOptions();
    options.intensity = 2.0F;
    copy.setOptions(options);
    EXPECT_EQ(environment.getOptions().intensity, 2.0F);
    EXPECT_EQ(environment.getVersion(), version + 1);

    // An app that writes the same value in every frame lets a still view hold still.
    copy.setOptions(options);
    EXPECT_EQ(environment.getVersion(), version + 1);
}

TEST_F(Environment3DTest, RefusesOptionsOutOfTheirRanges) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(static_cast<void>(Environment3D::create({.sky = Environment3D::Sky::Panorama})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.sky = Environment3D::Sky::Cube})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.color = {.g = nan}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.sky = Environment3D::Sky::Gradient, .gradient = {.horizonColor = {.r = nan}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.intensity = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.rotation = {.x = nan}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.rotation = {.x = 1.0F, .w = 1.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.background = {.rotation = {.w = 0.5F}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.ambientIntensity = nan})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.background = {.blur = 1.5F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.sky = Environment3D::Sky::Atmosphere, .background = {.ground = Environment3D::Ground{}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.background = {.ground = Environment3D::Ground{.radius = 2.0F, .height = 3.0F}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.atmosphere = {.hazeAnisotropy = 1.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.atmosphere = {.airHeight = 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.sky = Environment3D::Sky::Gradient, .clouds = {Environment3D::CloudLayer{}}})), std::invalid_argument);
    for (const Environment3D::CloudLayer& layer : {Environment3D::CloudLayer{.color = {.b = nan}}, Environment3D::CloudLayer{.coverage = 1.5F}, Environment3D::CloudLayer{.density = -1.0F}, Environment3D::CloudLayer{.height = 0.0F}, Environment3D::CloudLayer{.height = 2e5F}, Environment3D::CloudLayer{.size = 0.0F}, Environment3D::CloudLayer{.wind = {nan, 0.0F}}, Environment3D::CloudLayer{.shadow = 2.0F}, Environment3D::CloudLayer{.thickness = -1.0F}, Environment3D::CloudLayer{.thickness = 1e5F}, Environment3D::CloudLayer{.erosion = 2.0F}}) {
        EXPECT_THROW(static_cast<void>(Environment3D::create({.sky = Environment3D::Sky::Atmosphere, .clouds = {layer}})), std::invalid_argument);
    }

    constexpr Environment3D::CloudLayer kVolume{.thickness = 1000.0F};
    EXPECT_NO_THROW(static_cast<void>(Environment3D::create({.sky = Environment3D::Sky::Atmosphere, .clouds = {kVolume, Environment3D::CloudLayer{}}})));
    EXPECT_THROW(static_cast<void>(Environment3D::create({.sky = Environment3D::Sky::Atmosphere, .clouds = {kVolume, kVolume}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.resolution = 100})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Environment3D::create({.resolution = Environment3D::kMaxResolution * 2})), std::invalid_argument);

    // A refused change keeps the options and the version.
    Environment3D environment = Environment3D::create({});
    const std::uint32_t version = environment.getVersion();
    Environment3D::Options options = environment.getOptions();
    options.resolution = 3;
    EXPECT_THROW(environment.setOptions(options), std::invalid_argument);
    EXPECT_EQ(environment.getOptions().resolution, 256);
    EXPECT_EQ(environment.getVersion(), version);
}

} // namespace haylen::lighting3d
