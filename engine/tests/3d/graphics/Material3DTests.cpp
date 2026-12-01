#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

#include "haylen/3d/graphics/Material3D.hpp"

namespace haylen::graphics3d {

// Makes materials of 3D: shared handles whose changes every handle sees, numbers of their own and versions that grow, and the checks of their options.
class Material3DTest : public ::testing::Test {};

TEST_F(Material3DTest, SharesItsOptionsBetweenHandlesAndCountsItsChanges) {
    const Material3D first = Material3D::create();
    Material3D handle = first;
    const Material3D second = Material3D::create();
    EXPECT_EQ(handle, first);
    EXPECT_NE(second.getId(), first.getId());
    EXPECT_EQ(first.getVersion(), 1U);

    handle.setOptions({.alphaMode = Material3D::AlphaMode::Mask, .alphaCutoff = 0.25F, .doubleSided = true});
    EXPECT_EQ(first.getOptions().alphaMode, Material3D::AlphaMode::Mask);
    EXPECT_FLOAT_EQ(first.getOptions().alphaCutoff, 0.25F);
    EXPECT_TRUE(first.getOptions().doubleSided);
    EXPECT_EQ(first.getVersion(), 2U);
}

TEST_F(Material3DTest, RefusesSharesOutsideTheirRangeAndAColorThatIsNotFinite) {
    EXPECT_THROW(static_cast<void>(Material3D::create({.alphaCutoff = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.metallic = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.roughness = -0.1F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.occlusionStrength = 2.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.normalScale = std::numeric_limits<float>::infinity()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.emissiveColor = {.r = std::numeric_limits<float>::quiet_NaN()}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.emissiveStrength = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.baseColor = {.r = std::numeric_limits<float>::quiet_NaN()}})), std::invalid_argument);

    // A refused change keeps the options and the version that the material had.
    Material3D material = Material3D::create();
    EXPECT_THROW(material.setOptions({.alphaCutoff = -0.5F}), std::invalid_argument);
    EXPECT_FLOAT_EQ(material.getOptions().alphaCutoff, 0.5F);
    EXPECT_EQ(material.getVersion(), 1U);
}

} // namespace haylen::graphics3d
