#include <gtest/gtest.h>

#include <array>
#include <string_view>

#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::lighting3d {

class Light3DTest : public ::testing::Test {
  protected:
    // A profile of an IES file that shines alike along every direction of the half of space it faces and leaves the other half dark.
    [[nodiscard]] static LightProfile3D makeHalfProfile() {
        return LightProfile3D::fromIes("IESNA:LM-63-2002\nTILT=NONE\n1 1000 1 4 1 1 2 0 0 0\n1 1 100\n0 89.9 90.1 180\n0\n500 500 0 0\n", "lamps/half.ies");
    }
};

// The light that a source sends out in all spreads over the directions it shines along: every one, the cone of a spot, whose fade holds a third of its band, the half of space that an area faces, by the cosine, or the shares of a profile.
TEST_F(Light3DTest, SpreadsLumensOverTheDirectionsOfEachType) {
    struct Case {
        std::string_view name;
        Light3D light;
        float expected = 0.0F;
    };

    using Type = Light3D::Type;
    constexpr float kPi = math::Math::kPi;
    const std::array cases{
        Case{.name = "point", .light = {.type = Type::Point}, .expected = 800.0F / (4.0F * kPi)}, Case{.name = "hard spot", .light = {.type = Type::Spot, .innerConeAngle = kPi / 3.0F - 1e-4F, .outerConeAngle = kPi / 3.0F}, .expected = 800.0F / kPi}, Case{.name = "soft spot", .light = {.type = Type::Spot, .innerConeAngle = 0.0F, .outerConeAngle = kPi / 3.0F}, .expected = 800.0F / (2.0F * kPi * 0.5F / 3.0F)}, Case{.name = "rectangle", .light = {.type = Type::Rectangle, .size = {2.0F, 0.5F}}, .expected = 800.0F / kPi}, Case{.name = "disk", .light = {.type = Type::Disk, .size = {2.0F, 2.0F}}, .expected = 800.0F / (kPi * kPi)}, Case{.name = "profile", .light = {.type = Type::Point, .profile = makeHalfProfile()}, .expected = 800.0F / (2.0F * kPi)},
    };

    for (const Case& entry : cases) {
        Light3D light = entry.light;
        light.intensity = 800.0F;
        EXPECT_FLOAT_EQ(light.getStandardIntensity(), 800.0F) << entry.name;

        light.intensityUnit = Light3D::IntensityUnit::Lumens;
        EXPECT_NEAR(light.getStandardIntensity(), entry.expected, entry.expected * 0.01F) << entry.name;
    }
}

// A warm bulb turns white toward red and a clear sky toward blue, both as bright as the white they tint, in the shares of the spectrum of a black body beside that of 6500 kelvin.
TEST_F(Light3DTest, TintsItsColorByItsTemperature) {
    const math::Color warm = Light3D{.temperature = 2700.0F}.getLinearColor();
    EXPECT_NEAR(warm.r, 1.867F, 0.02F);
    EXPECT_NEAR(warm.g, 0.825F, 0.02F);
    EXPECT_NEAR(warm.b, 0.185F, 0.02F);

    const math::Color cool = Light3D{.temperature = 15000.0F}.getLinearColor();
    EXPECT_GT(cool.b, 1.2F);
    EXPECT_LT(cool.r, 0.9F);

    for (const math::Color color : {warm, cool}) {
        EXPECT_NEAR(color.r * 0.2126F + color.g * 0.7152F + color.b * 0.0722F, 1.0F, 1e-4F);
    }
}

TEST_F(Light3DTest, TakesARightAngleAsPeopleWriteItForItsCone) {
    const Light3D checked = Light3D::check({.type = Light3D::Type::Spot, .outerConeAngle = 1.5708F});
    EXPECT_EQ(checked.outerConeAngle, math::Math::kHalfPi);
}

} // namespace haylen::lighting3d
