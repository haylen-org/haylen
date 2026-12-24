#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "haylen/math/Noise3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

class Noise3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math') noise = m.noise3d(7)");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    float number(const std::string& expression) {
        return std::stof(lua("return " + expression));
    }

    test::LuaFixture fixture;
};

TEST_F(Noise3DTest, SamplesEveryNoiseInThreeAndFourDimensions) {
    EXPECT_EQ(lua("return noise:perlin(4, -2, 9) .. ' ' .. noise:perlin(4, -2, 9, 1)"), "0.0 0.0");

    const haylen::math::Noise3D noise(7);
    const haylen::math::Vec3 place{1.3F, 2.7F, -0.4F};
    const haylen::math::Vec4 later{1.3F, 2.7F, -0.4F, 0.6F};
    EXPECT_FLOAT_EQ(number("noise:perlin(1.3, 2.7, -0.4)"), noise.perlin(place));
    EXPECT_FLOAT_EQ(number("noise:perlin(1.3, 2.7, -0.4, 0.6)"), noise.perlin(later));
    EXPECT_FLOAT_EQ(number("noise:simplex(1.3, 2.7, -0.4)"), noise.simplex(place));
    EXPECT_FLOAT_EQ(number("noise:simplex(1.3, 2.7, -0.4, 0.6)"), noise.simplex(later));
    EXPECT_FLOAT_EQ(number("noise:value(1.3, 2.7, -0.4)"), noise.value(place));
    EXPECT_FLOAT_EQ(number("noise:value(1.3, 2.7, -0.4, 0.6)"), noise.value(later));

    const haylen::math::Noise3D::Cellular cells = noise.cellular(place);
    EXPECT_FLOAT_EQ(number("(noise:cellular(1.3, 2.7, -0.4))"), cells.nearest);
    EXPECT_FLOAT_EQ(number("select(2, noise:cellular(1.3, 2.7, -0.4))"), cells.second);
    EXPECT_FLOAT_EQ(number("select(3, noise:cellular(1.3, 2.7, -0.4))"), cells.cell);
    EXPECT_FLOAT_EQ(number("(noise:cellular(1.3, 2.7, -0.4, 0.6))"), noise.cellular(later).nearest);
}

TEST_F(Noise3DTest, SumsFractalsAndWarpsPoints) {
    EXPECT_EQ(lua("return tostring(noise:fractal(1.3, 2.7, -0.4, {octaves = 1}) == noise:simplex(1.3, 2.7, -0.4))"), "true");

    // Every option reaches the noise, so each one changes the value that the defaults give.
    const haylen::math::Noise3D noise(7);
    using Options = haylen::math::Noise3D::FractalOptions;
    const haylen::math::Vec3 place{1.3F, 2.7F, -0.4F};
    const float plain = noise.fractal(place, {});
    EXPECT_FLOAT_EQ(number("noise:fractal(1.3, 2.7, -0.4)"), plain);
    for (const auto& [text, options] : std::vector<std::pair<std::string, Options>>{{"basis = 'perlin'", {.basis = haylen::math::Noise3D::Basis::Perlin}}, {"fractal = 'ridged'", {.fractal = haylen::math::Noise3D::Fractal::Ridged}}, {"octaves = 2", {.octaves = 2}}, {"lacunarity = 1.7", {.lacunarity = 1.7F}}, {"gain = 0.8", {.gain = 0.8F}}, {"fractal = 'pingPong', pingPongStrength = 3", {.fractal = haylen::math::Noise3D::Fractal::PingPong, .pingPongStrength = 3.0F}}}) {
        const float value = number("noise:fractal(1.3, 2.7, -0.4, {" + text + "})");
        EXPECT_FLOAT_EQ(value, noise.fractal(place, options)) << text;
        EXPECT_NE(value, plain) << text;
    }

    EXPECT_FLOAT_EQ(number("noise:fractal(1.3, 2.7, -0.4, 0.6, {octaves = 2})"), noise.fractal(haylen::math::Vec4{1.3F, 2.7F, -0.4F, 0.6F}, {.octaves = 2}));

    EXPECT_EQ(lua("local x, y, z = noise:warp(1.3, 2.7, -0.4, 0) return tostring(m.vec3(x, y, z) == m.vec3(1.3, 2.7, -0.4))"), "true");
    const haylen::math::Vec3 warped = noise.warp(place, 2.0F, 0.5F, 2);
    EXPECT_FLOAT_EQ(number("(noise:warp(1.3, 2.7, -0.4, 2, 0.5, 2))"), warped.x);
    EXPECT_FLOAT_EQ(number("select(2, noise:warp(1.3, 2.7, -0.4, 2, 0.5, 2))"), warped.y);
    EXPECT_FLOAT_EQ(number("select(3, noise:warp(1.3, 2.7, -0.4, 2, 0.5, 2))"), warped.z);
    EXPECT_GT((warped - place).getLength(), 0.01F);
    EXPECT_NE(lua("return noise:fractal(1, 2, 3, {octaves = 40})").find("The octaves must be a whole number from 1 to 16."), std::string::npos);
    EXPECT_NE(lua("return noise:fractal(1, 2, 3, {fractal = 'wavy'})").find("wavy"), std::string::npos);
    EXPECT_NE(lua("return noise:fractal(1, 2, 3, {bend = 1})").find("Unknown option \"bend\"."), std::string::npos);
}

TEST_F(Noise3DTest, SpreadsRandomPointsAndPoissonPointsIn3D) {
    fixture.runLua("random = m.random(3)");
    EXPECT_EQ(lua("return string.format('%.3f', random:onSphere(2):length())"), "2.000");
    EXPECT_EQ(lua("return tostring(random:inSphere():length() <= 1 and random:inBox(m.box3d({0, 0, 0}, {1, 2, 3})).y <= 2)"), "true");
    EXPECT_EQ(lua("return tostring(random:inCone({0, 1, 0}, 0.2):dot({0, 1, 0}) >= math.cos(0.2) - 1e-4)"), "true");
    EXPECT_NE(lua("return random:inCone({0, 0, 0}, 0.2)").find("The vector has no direction, because its length is zero."), std::string::npos);
    EXPECT_NE(lua("return random:inCone({0, 1, 0}, 5)").find("A random cone needs an angle from 0 to pi radians."), std::string::npos);
    EXPECT_EQ(lua("local points = m.poissonDisk3d({volume = m.box3d({0, 0, 0}, {6, 6, 6}), minimumDistance = 1.5, seed = 2}) local again = m.poissonDisk3d({volume = m.box3d({0, 0, 0}, {6, 6, 6}), minimumDistance = 1.5, seed = 2}) return tostring(#points > 20 and #points == #again and points[1] == again[1])"), "true");
    EXPECT_EQ(lua("local points = m.poissonDisk3d({volume = m.box3d({0, 0, 0}, {6, 6, 6}), minimumDistance = 2, accept = function(point) return point.y > 3 end}) for _, point in ipairs(points) do if point.y <= 3 then return 'below' end end return 'above'"), "above");
    EXPECT_NE(lua("return m.poissonDisk3d({volume = m.box3d({0, 0, 0}, {6, 6, 6}), attempts = 0})").find("Poisson sampling needs between 1 and 1000 attempts."), std::string::npos);
}

} // namespace haylen::lua::math
