#include <gtest/gtest.h>

#include <cmath>

#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

class LightHarmonics3DTest : public ::testing::Test {
  protected:
    // The light that comes from the directions above a height, each of a radiance of 1, over directions that spread evenly around the point.
    [[nodiscard]] static LightHarmonics3D gather(float height) {
        constexpr int kDirections = 4096;
        constexpr float kGoldenAngle = 2.39996323F;
        LightHarmonics3D light;
        for (int index = 0; index < kDirections; ++index) {
            const float y = 1.0F - (2.0F * static_cast<float>(index) + 1.0F) / static_cast<float>(kDirections);
            const float across = std::sqrt(1.0F - y * y);
            const float angle = kGoldenAngle * static_cast<float>(index);
            if (y > height) {
                light.addLight({across * std::cos(angle), y, across * std::sin(angle)}, {1.0F, 0.5F, 0.0F}, 4.0F * math::Math::kPi / static_cast<float>(kDirections));
            }
        }

        return light;
    }
};

// Light of one radiance from every side gives any surface pi times the radiance, a sky without a ground gives half of it to a wall and all of it to a floor, and a ceiling under it takes none.
TEST_F(LightHarmonics3DTest, GivesASurfaceTheLightOfTheSidesThatItFaces) {
    const LightHarmonics3D around = gather(-1.0F);
    for (const math::Vec3 normal : {math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.6F, 0.0F, -0.8F}}) {
        EXPECT_NEAR(around.getIlluminance(normal).x, math::Math::kPi, 0.01F);
        EXPECT_NEAR(around.getIlluminance(normal).y, math::Math::kPi * 0.5F, 0.01F);
        EXPECT_NEAR(around.getIlluminance(normal).z, 0.0F, 0.01F);
    }

    const LightHarmonics3D sky = gather(0.0F);
    EXPECT_NEAR(sky.getIlluminance({0.0F, 1.0F, 0.0F}).x, math::Math::kPi, 0.01F);
    EXPECT_NEAR(sky.getIlluminance({0.0F, 0.0F, 1.0F}).x, math::Math::kPi * 0.5F, 0.01F);
    EXPECT_NEAR(sky.getIlluminance({0.0F, -1.0F, 0.0F}).x, 0.0F, 0.01F);
}

// Nine harmonics of a narrow light swing below 0 on the sides that turn away from it, where a surface takes no light instead of losing some.
TEST_F(LightHarmonics3DTest, NeverTakesLightAwayFromASurface) {
    LightHarmonics3D lamp;
    lamp.addLight({0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F}, 1.0F);
    EXPECT_GT(lamp.getIlluminance({0.0F, 1.0F, 0.0F}).x, 0.9F);
    EXPECT_EQ(lamp.getIlluminance({0.8F, -0.6F, 0.0F}).x, 0.0F);
}

} // namespace haylen::lighting3d
