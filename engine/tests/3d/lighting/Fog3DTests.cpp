#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>

#include "haylen/3d/lighting/Fog3D.hpp"

namespace haylen::lighting3d {

// Makes fogs and changes their options, which every copy of one fog shares.
class Fog3DTest : public ::testing::Test {};

TEST_F(Fog3DTest, SharesItsOptionsBetweenCopiesAndCountsItsChanges) {
    const Fog3D fog = Fog3D::create({.density = 0.1F});
    Fog3D copy = fog;
    const Fog3D other = Fog3D::create({.density = 0.1F});
    EXPECT_EQ(copy, fog);
    EXPECT_NE(other, fog);

    const std::uint32_t version = fog.getVersion();
    Fog3D::Options options = copy.getOptions();
    options.density = 0.2F;
    copy.setOptions(options);
    EXPECT_EQ(fog.getOptions().density, 0.2F);
    EXPECT_EQ(fog.getVersion(), version + 1);
}

TEST_F(Fog3DTest, RefusesOptionsOutOfTheirRangesAndKeepsItsOwn) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const std::array<Fog3D::Options, 11> refused{{
        {.intensity = -1.0F},
        {.environment = 1.5F},
        {.density = nan},
        {.height = nan},
        {.heightFalloff = -1.0F},
        {.startDistance = -1.0F},
        {.maxOpacity = 1.5F},
        {.anisotropy = 1.0F},
        {.volumetricDistance = 0.0F},
        {.falloff = Fog3D::Falloff::Linear, .startDistance = 10.0F, .endDistance = 10.0F},
        {.falloff = Fog3D::Falloff::Linear, .heightFalloff = 0.1F},
    }};
    Fog3D fog = Fog3D::create({});
    const std::uint32_t version = fog.getVersion();
    for (const Fog3D::Options& options : refused) {
        EXPECT_THROW(static_cast<void>(Fog3D::create(options)), std::invalid_argument);
        EXPECT_THROW(fog.setOptions(options), std::invalid_argument);
    }

    EXPECT_EQ(fog.getOptions(), Fog3D::Options{});
    EXPECT_EQ(fog.getVersion(), version);
}

} // namespace haylen::lighting3d
