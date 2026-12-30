#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <string>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/Rect2D.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

class MathTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(MathTest, WorksWithVectors) {
    EXPECT_EQ(lua("local v = m.vec2(3, 4) return v:length() .. ' ' .. v:lengthSquared()"), "5.0 25.0");
    EXPECT_EQ(lua("return tostring(m.vec2(1, 2) + m.vec2(3, 4))"), "Vec2(4.0, 6.0)");
    EXPECT_EQ(lua("local v = (m.vec2(4, 2) - {x = 1, y = 1}) * 2 / 2 return v.x .. ',' .. v.y"), "3.0,1.0");
    EXPECT_EQ(lua("local v = 2 * m.vec2(1, 2) * m.vec2(2, 2) / m.vec2(2, 4) return v.x .. ',' .. v.y"), "2.0,2.0");
    EXPECT_EQ(lua("local v = -m.vec2(1, -2) return v:unpack()"), "-1.0");
    EXPECT_EQ(lua("return m.vec2(1, 2) == m.vec2(1, 2) and m.vec2(1, 2) ~= m.vec2(2, 1)"), "true");

    // Values of two types compare as every value of Lua does, so neither equals the other and no error rises.
    EXPECT_EQ(lua("return m.vec2(1, 2) == m.color(1, 2, 0, 1) or m.quat() == m.vec4() or m.mat4() == m.transform3d() or m.rect2d(0, 0, 1, 1) == m.vec2()"), "false");
    EXPECT_EQ(lua("return m.vec2(10, 0):normalized().x .. ' ' .. m.vec2(1, 0):dot({0, 1}) .. ' ' .. m.vec2(1, 0):cross({0, 1})"), "1.0 0.0 1.0");
    EXPECT_EQ(lua("return m.vec2(0, 0):distance({3, 4}) .. ' ' .. m.vec2(0, 0):lerp({10, 0}, 0.5).x"), "5.0 5.0");
    EXPECT_EQ(lua("local v = m.vec2(1, 0):rotated(m.pi / 2) return m.approximately(v.x, 0) and m.approximately(v.y, 1)"), "true");
    EXPECT_EQ(lua("return m.vec2(0, 1):angle() == m.pi / 2 and m.vec2(1, 0):perpendicular().y == 1"), "true");
    EXPECT_EQ(lua("return m.vec2(30, 40):clampedLength(5):length()"), "5.0");
    EXPECT_EQ(lua("return m.vec2().x"), "0.0");
    EXPECT_NE(lua("return m.vec2(1, 1) + 'x'").find("error: "), std::string::npos);

    EXPECT_EQ(lua("local v = m.fromAngle(m.halfPi, 2) return m.approximately(v.x, 0) and m.approximately(v.y, 2) and m.fromAngle(0).x == 1"), "true");
    EXPECT_EQ(lua("return m.vec2(1, 1):distanceSquared({4, 5})"), "25.0");
    EXPECT_EQ(lua("return tostring(m.vec2(1, 5):min({2, 3})) .. ' ' .. tostring(m.vec2(1, 5):max({2, 3}))"), "Vec2(1.0, 3.0) Vec2(2.0, 5.0)");
    EXPECT_EQ(lua("return tostring(m.vec2(1.7, -1.2):floor()) .. ' ' .. tostring(m.vec2(1.5, -1.4):round())"), "Vec2(1.0, -2.0) Vec2(2.0, -1.0)");
    EXPECT_EQ(lua("return tostring(m.vec2():isZero()) .. ' ' .. tostring(m.vec2(0, 1):isZero())"), "true false");
    EXPECT_EQ(lua("return tostring(m.vec2(1, 2):isFinite()) .. ' ' .. tostring(m.vec2(1 / 0, 0):isFinite())"), "true false");
}

// A wrong name of a field hands a maker nil, which is an error with the name of the maker and the place of the number, while a call that ends early still takes the defaults.
TEST_F(MathTest, RefusesANilInPlaceOfAComponent) {
    // clang-format off
    const std::array<std::array<std::string, 3>, 12> calls{{
        {"m.vec2(moved.dx, moved.dy)", "#1", "vec2"},
        {"m.vec2(1, moved.dy)", "#2", "vec2"},
        {"m.vec2(nobody)", "#1", "vec2"},
        {"m.vec3(1, moved.y, 3)", "#2", "vec3"},
        {"m.dvec3(1, 2, moved.z)", "#3", "dvec3"},
        {"m.vec4(1, 2, 3, moved.w)", "#4", "vec4"},
        {"m.quat(moved.x)", "#1", "quat"},
        {"m.quat(0, 0, 0, moved.w)", "#4", "quat"},
        {"m.rect2d(1, 2, moved.width, 4)", "#3", "rect2d"},
        {"m.color(1, moved.g, 1)", "#2", "color"},
        {"m.spherical(moved.radius)", "#1", "spherical"},
        {"m.cylindrical(moved.radius)", "#1", "cylindrical"},
    }};
    // clang-format on
    for (const auto& [call, place, maker] : calls) {
        const std::string answer = lua("local moved, nobody = {} return " + call);
        EXPECT_NE(answer.find("bad argument " + place + " to '" + maker + "' (number expected, got nil)"), std::string::npos) << call << ": " << answer;
    }

    EXPECT_NE(lua("return m.vec2({dx = 1, dy = 2})").find("Expected a number in field \"x\"."), std::string::npos);
    EXPECT_NE(lua("return m.rect2d({x = 1, y = 2, w = 3, h = 4})").find("Expected a number in field \"width\"."), std::string::npos);
    EXPECT_EQ(lua("return tostring(m.vec2()) .. tostring(m.vec2(1)) .. tostring(m.rect2d(1, 2)) .. tostring(m.color())"), "Vec2(0.0, 0.0)Vec2(1.0, 0.0)Rect2D(1.0, 2.0, 0.0, 0.0)#FFFFFFFF");
}

TEST_F(MathTest, WorksWithRectangles) {
    lua("r = m.rect2d(10, 20, 100, 50)");
    EXPECT_EQ(lua("return r:left() .. ' ' .. r:right() .. ' ' .. r:top() .. ' ' .. r:bottom()"), "10.0 110.0 20.0 70.0");
    EXPECT_EQ(lua("return r:center().x .. ' ' .. r:size().y .. ' ' .. tostring(r:isEmpty())"), "60.0 50.0 false");
    EXPECT_EQ(lua("return r:contains({x = 15, y = 25}) and r:contains(m.vec2(20, 30)) and r:contains({x = 20, y = 30, width = 5, height = 5}) and r:contains({20, 30, 5, 5})"), "true");
    EXPECT_EQ(lua("return r:contains(m.rect2d(0, 0, 500, 500)) or r:contains({15, 25, 500, 500})"), "false");
    EXPECT_EQ(lua("return r:intersects({x = 100, y = 60, width = 50, height = 50}) and r:intersection(m.rect2d(100, 60, 50, 50)).width == 10"), "true");
    EXPECT_EQ(lua("return r:merged(m.rect2d(0, 0, 1, 1)).x .. ' ' .. r:expanded(5).width"), "0.0 110.0");
    EXPECT_EQ(lua("return r == m.rect2d(10, 20, 100, 50)"), "true");
    EXPECT_EQ(lua("return tostring(m.rect2d(1, 2, 3, 4))"), "Rect2D(1.0, 2.0, 3.0, 4.0)");
    EXPECT_NE(lua("return r:contains('x')").find("error: "), std::string::npos);

    EXPECT_EQ(lua("return tostring(m.rect2dFromMinMax({10, 20}, {110, 70})) .. ' ' .. tostring(m.rect2dFromCenter({60, 45}, {100, 50}))"), "Rect2D(10.0, 20.0, 100.0, 50.0) Rect2D(10.0, 20.0, 100.0, 50.0)");
    EXPECT_EQ(lua("return tostring(r:position()) .. ' ' .. tostring(r:min()) .. ' ' .. tostring(r:max()) .. ' ' .. r:area()"), "Vec2(10.0, 20.0) Vec2(10.0, 20.0) Vec2(110.0, 70.0) 5000.0");
    EXPECT_EQ(lua("return tostring(r:inset(5)) .. ' ' .. tostring(r:inset({left = 10, top = 0, right = 20, bottom = 5}))"), "Rect2D(15.0, 25.0, 90.0, 40.0) Rect2D(20.0, 20.0, 70.0, 45.0)");
    EXPECT_EQ(lua("return tostring(r:inset({60, 30, 60, 30}))"), "Rect2D(70.0, 50.0, 0.0, 0.0)");
    EXPECT_EQ(lua("return tostring(r:translated({-10, 5})) .. ' ' .. tostring(r:clamp({500, -3}))"), "Rect2D(0.0, 25.0, 100.0, 50.0) Vec2(110.0, 20.0)");
    EXPECT_NE(lua("return r:inset({1, 2, 3})").find("Expected a number in field \"bottom\"."), std::string::npos);
    EXPECT_NE(lua("return r:inset('wide')").find("bad argument #1 to 'inset' (number or table with left, top, right and bottom expected, got string)"), std::string::npos);
}

TEST_F(MathTest, WorksWithColors) {
    EXPECT_EQ(lua("return m.color('#FF8000'):toHex()"), "#FFFF8000");
    EXPECT_EQ(lua("return tostring(m.color(1, 0, 0, 0.5))"), "#80FF0000");
    EXPECT_EQ(lua("return m.color():toHex()"), "#FFFFFFFF");
    EXPECT_EQ(lua("return m.color(1, 1, 1):withAlpha(0):toHex()"), "#00FFFFFF");
    EXPECT_EQ(lua("return m.color(0, 0, 0):lerp({1, 1, 1, 1}, 0.5).r"), "0.5");
    EXPECT_EQ(lua("return (m.color(1, 0.5, 1) * m.color(0.5, 1, 1)).g"), "0.5");
    EXPECT_EQ(lua("return m.fromHsv(m.tau / 3, 1, 1):toHex()"), "#FF00FF00");
    EXPECT_EQ(lua("return m.color('#00000000') == m.color(0, 0, 0, 0)"), "true");
    EXPECT_NE(lua("return m.color('#GG0000')").find("error: "), std::string::npos);

    EXPECT_EQ(lua("return m.white():toHex() .. ' ' .. m.black():toHex() .. ' ' .. m.transparent():toHex()"), "#FFFFFFFF #FF000000 #00000000");
    EXPECT_EQ(lua("return m.fromRgba8(255, 128, 0):toHex() .. ' ' .. m.fromRgba8(0, 0, 255, 64):toHex()"), "#FFFF8000 #400000FF");
    EXPECT_EQ(lua("return m.fromHex(0x80FF8000):toHex()"), "#80FF8000");
    EXPECT_EQ(lua("local c = m.color(1, 0.5, 0, 0.5):premultiplied() return c.r .. ' ' .. c.g .. ' ' .. c.a"), "0.5 0.25 0.5");
    EXPECT_NE(lua("return m.fromRgba8(256, 0, 0)").find("bad argument #1 to 'fromRgba8' (expected an integer from 0 to 255)"), std::string::npos);
    EXPECT_NE(lua("return m.fromHex(-1)").find("bad argument #1 to 'fromHex' (expected an integer from 0 to 0xFFFFFFFF)"), std::string::npos);
}

TEST_F(MathTest, ComposesTransforms) {
    lua("t = m.transform2d({10, 0}, m.pi / 2, {2, 2})");
    EXPECT_EQ(lua("local p = t:apply({1, 0}) return m.approximately(p.x, 10) and m.approximately(p.y, 2)"), "true");
    EXPECT_EQ(lua("local v = t:applyVector({1, 0}) return m.approximately(v.x, 0) and m.approximately(v.y, 2)"), "true");
    EXPECT_EQ(lua("local p = t:inverse():apply(t:apply({3, 4})) return m.approximately(p.x, 3) and m.approximately(p.y, 4)"), "true");
    EXPECT_EQ(lua("local p = (t * m.transform2d({1, 1})):apply({0, 0}) return m.approximately(p.x, 8) and m.approximately(p.y, 2)"), "true");

    EXPECT_EQ(lua("return m.approximately(t.a, 0) and m.approximately(t.b, 2) and m.approximately(t.c, -2) and m.approximately(t.d, 0) and t.tx == 10 and t.ty == 0"), "true");
    EXPECT_EQ(lua("local u = m.transform2d() u.tx, u.d = 5, 3 return tostring(u:apply({1, 1})) .. ' ' .. u:determinant()"), "Vec2(6.0, 3.0) 3.0");
    EXPECT_EQ(lua("return tostring(m.transform2dFromTranslation({3, 4}):translation()) .. ' ' .. tostring(m.transform2dFromScale({2, 3}):apply({1, 1}))"), "Vec2(3.0, 4.0) Vec2(2.0, 3.0)");
    EXPECT_EQ(lua("local p = m.transform2dFromRotation(m.halfPi):apply({1, 0}) return m.approximately(p.x, 0) and m.approximately(p.y, 1) and m.approximately(t:determinant(), 4)"), "true");
    EXPECT_EQ(lua("local s = m.transform2d({0, 0}, 0, {1, 1}, {m.pi / 4, 0}) local p = s:apply({0, 1}) return m.approximately(p.x, -math.sqrt(0.5)) and m.approximately(s:apply({1, 0}).y, 0)"), "true");
}

TEST_F(MathTest, RefusesAPositionThatHoldsThePartsOfItsTransform) {
    const std::string call = " has no effect. Give it as an argument of its own, as in \"m.transform2d(position, rotation, scale, skew)\".";
    for (const std::string part : {"rotation", "scale", "skew"}) {
        SCOPED_TRACE(part);
        EXPECT_NE(lua("return m.transform2d({x = 1, y = 2, " + part + " = 1})").find("The \"" + part + "\" in the table of the position" + call), std::string::npos);
    }
    EXPECT_NE(lua("return m.transform2d({position = {1, 2}, rotation = 1}, nil, nil)").find("The \"rotation\" in the table of the position" + call), std::string::npos);

    // An object of the app stands as a position, and its own rotation goes beside it.
    EXPECT_EQ(lua("local touch = {x = 1, y = 2, id = 7} return tostring(m.transform2d(touch):translation())"), "Vec2(1.0, 2.0)");
    EXPECT_EQ(lua("local crate = {x = 1, y = 2, rotation = m.pi, scale = 3} local p = m.transform2d(crate, crate.rotation):apply({1, 0}) return m.approximately(p.x, 0) and m.approximately(p.y, 2)"), "true");
}

TEST_F(MathTest, GeneratesDeterministicRandomValuesAndNoise) {
    EXPECT_EQ(lua("local a, b = m.random(7), m.random(7) return a:nextFloat() == b:nextFloat() and a:integer(1, 6) == b:integer(1, 6)"), "true");
    EXPECT_EQ(lua("local r = m.random(1) for i = 1, 100 do local v = r:range(2, 3) if v < 2 or v > 3 then return false end end return true"), "true");
    EXPECT_EQ(lua("local r = m.random(1) return r:chance(1) and not r:chance(0)"), "true");
    EXPECT_EQ(lua("local r = m.random(1) return r:weightedIndex({0, 0, 1})"), "3");
    EXPECT_EQ(lua("local r = m.random(3) local t = r:shuffle({1, 2, 3, 4, 5}) table.sort(t) return table.concat(t)"), "12345");
    EXPECT_EQ(lua("local r = m.random(5) local first = r:nextFloat() r:reseed(5) return r:nextFloat() == first"), "true");
    EXPECT_EQ(lua("return m.random():save() == m.random():save()"), "false") << "A generator without a seed never repeats another one.";
    EXPECT_NE(lua("return m.random(1):weightedIndex({})").find("expected at least one weight"), std::string::npos);

    EXPECT_EQ(lua("local n = m.noise2d(4) return n:perlin(1.5, 2.5) == m.noise2d(4):perlin(1.5, 2.5)"), "true");
    EXPECT_EQ(lua("local n = m.noise2d(4) local v = n:simplex(0.3, 0.7) return v >= -1 and v <= 1"), "true");
    EXPECT_EQ(lua("local n = m.noise2d() return n:fractal(0.5, 0.5) ~= n:fractal(0.5, 0.5, {octaves = 2, lacunarity = 3, gain = 0.25})"), "true");
}

TEST_F(MathTest, SamplesGridsOfNoiseInOneCall) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local n = m.noise2d(7)
        local grid = n:sampleGrid({columns = 64, rows = 48, x = 2, y = -1, step = 0.125, octaves = 3})
        for row = 0, 47, 5 do
            for column = 0, 63, 7 do
                if math.abs(grid[row * 64 + column + 1] - n:fractal(2 + column * 0.125, -1 + row * 0.125, {octaves = 3})) > 1e-6 then return 'differs' end
            end
        end
        local kinds = {}
        for _, kind in ipairs({'perlin', 'simplex', 'cellular'}) do
            local into = require('haylen.collections').newFloatBuffer(12)
            n:sampleGrid({kind = kind, columns = 4, rows = 3, step = {0.5, 0.25}, into = into})
            local expected = kind == 'cellular' and (n:cellular(1.5, 0.5)) or n[kind](n, 1.5, 0.5)
            kinds[#kinds + 1] = math.abs(into[2 * 4 + 3 + 1] - expected) < 1e-6 and 'same' or 'differs'
        end
        return #grid .. ' ' .. table.concat(kinds, ' ')
    )"), "3072 same same same");
    // clang-format on

    fixture.runLua("done = nil require('async').spawn(function() local grid = m.noise2d(7):sampleGridAsync({columns = 32, rows = 32}):await() done = #grid .. ' ' .. tostring(grid[33] == m.noise2d(7):fractal(0, 1)) end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return lua("return tostring(done)") != "nil"; }));
    EXPECT_EQ(lua("return done"), "1024 true");

    EXPECT_NE(lua("m.noise2d():sampleGrid({rows = 2})").find("The option \"columns\" is required."), std::string::npos);
    EXPECT_NE(lua("m.noise2d():sampleGrid({columns = 0, rows = 2})").find("The option \"columns\" must be a whole number from 1 to 16384."), std::string::npos);
    EXPECT_NE(lua("m.noise2d():sampleGrid({columns = 16384, rows = 16384})").find("more than the limit of 16777216."), std::string::npos);
    EXPECT_NE(lua("m.noise2d():sampleGrid({columns = 2, rows = 2, kind = 'value'})").find("The option \"kind\" must be \"perlin\", \"simplex\", \"fractal\" or \"cellular\"."), std::string::npos);
    EXPECT_NE(lua("m.noise2d():sampleGrid({columns = 2, rows = 2, octaves = 40})").find("The option \"octaves\" must be a whole number from 1 to 16."), std::string::npos);
    EXPECT_NE(lua("m.noise2d():sampleGrid({columns = 4, rows = 4, into = require('haylen.collections').newFloatBuffer(8)})").find("The buffer of \"into\" holds 8 floats, fewer than the 16 samples of the grid."), std::string::npos);
    EXPECT_NE(lua("m.noise2d():sampleGridAsync({columns = 2, rows = 2, into = require('haylen.collections').newFloatBuffer(8)})").find("Unknown option \"into\"."), std::string::npos);
}

// A grid of noise sampled on the task pool gives its call up when the owner ends or the cancellation is cancelled first, and the app goes on.
TEST_F(MathTest, GivesUpAGridOfNoiseWhenTheOwnerOrTheCancellationEndsFirst) {
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        noise = m.noise2d(7)
        giveUp('noise:sampleGridAsync', 'owner', noise:sampleGridAsync({columns = 32, rows = 32, owner = owner}))
        giveUp('noise:sampleGridAsync', 'cancel', noise:sampleGridAsync({columns = 32, rows = 32, cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(lua("noise:sampleGridAsync({columns = 2, rows = 2, owners = {}})").find("Unknown option \"owners\"."), std::string::npos);
}

TEST_F(MathTest, BoundsTheOctavesOfNoise) {
    EXPECT_EQ(lua("local n = m.noise2d(3) local x, y = n:warp(1, 2, 4, 1, 16) return type(n:fractal(0.5, 0.25, {octaves = 16})) .. ' ' .. type(x)"), "number number");

    for (const std::string call : {"warp(1, 2, 4, 1, 17)", "warp(1, 2, 4, 1, 1000000000)"}) {
        EXPECT_NE(lua("m.noise2d(3):" + call).find("The octaves must be a whole number from 1 to 16."), std::string::npos) << call;
    }

    for (const std::string call : {"{octaves = 17}", "{octaves = 0}"}) {
        EXPECT_NE(lua("m.noise2d(3):fractal(0.5, 0.25, " + call + ")").find("The option \"octaves\" must be a whole number from 1 to 16."), std::string::npos) << call;
    }

    EXPECT_NE(lua("m.noise2d(3):fractal(0.5, 0.25, 3)").find("table expected"), std::string::npos);
    EXPECT_NE(lua("m.noise2d(3):warp(1, 2, 4, 1, 2^32 + 3)").find("error: "), std::string::npos);
}

TEST_F(MathTest, ProvidesScalarHelpers) {
    EXPECT_EQ(lua("return m.ease('linear', 0.25) .. ' ' .. m.ease('quadIn', 0.5)"), "0.25 0.25");
    EXPECT_NE(lua("return m.ease('bouncy', 0.5)").find("error: "), std::string::npos);
    EXPECT_EQ(lua("return m.clamp(5, 0, 1) .. ' ' .. m.lerp(0, 10, 0.5) .. ' ' .. m.inverseLerp(0, 10, 5)"), "1.0 5.0 0.5");
    EXPECT_EQ(lua("return m.remap(5, 0, 10, 100, 200) .. ' ' .. m.smoothstep(0, 1, 0.5) .. ' ' .. m.moveToward(0, 10, 3)"), "150.0 0.5 3.0");
    EXPECT_EQ(lua("return m.approximately(m.wrapAngle(3 * m.pi), m.pi) or m.approximately(m.wrapAngle(3 * m.pi), -m.pi)"), "true");
    EXPECT_EQ(lua("return m.dampFactor(10, 0) .. ' ' .. m.degrees(m.pi) .. ' ' .. tostring(m.approximately(m.radians(180), m.pi))"), "0.0 180.0 true");
    EXPECT_EQ(lua("return m.approximately(1, 1.05, 0.1) and not m.approximately(1, 1.05)"), "true");
    EXPECT_EQ(lua("return m.tau == 2 * m.pi and m.halfPi == m.pi / 2"), "true");
    EXPECT_EQ(lua("return m.approximately(m.standardGravity, 9.80665)"), "true");
    EXPECT_EQ(lua("return m.sign(-3) .. ' ' .. m.sign(0) .. ' ' .. m.sign(0.2)"), "-1.0 0.0 1.0");
    EXPECT_EQ(lua("return m.saturate(1.5) .. ' ' .. m.saturate(-2) .. ' ' .. m.saturate(0.25)"), "1.0 0.0 0.25");
    EXPECT_EQ(lua("return m.sin(0) .. ' ' .. m.cos(0) .. ' ' .. m.exp(0) .. ' ' .. m.asin(0) .. ' ' .. m.pow(4, 0.5)"), "0.0 1.0 1.0 0.0 2.0");
    EXPECT_EQ(lua("return tostring(m.approximately(m.asin(0.5), m.pi / 6) and m.asin(2) ~= m.asin(2))"), "true");
    EXPECT_EQ(lua("return tostring(m.approximately(m.acos(0.5), m.pi / 3) and m.acos(-1) == m.pi and m.approximately(m.atan2(1, -1), 3 * m.pi / 4))"), "true");
    EXPECT_EQ(lua("return tostring(m.approximately(m.sin(m.pi / 6), 0.5) and m.approximately(m.cos(m.pi / 3), 0.5) and m.approximately(m.exp(1), 2.7182817))"), "true");
    EXPECT_EQ(lua("return m.ease({steps = 16777216}, 0.5)"), "0.5");
    EXPECT_NE(lua("return m.ease({steps = 16777217}, 0.5)").find("A steps curve needs between 1 and 16777216 steps."), std::string::npos);
}

// Curves push back in the form Lua reads them, and a curve of a C++ function pushes as a value Lua calls like a function.
TEST_F(MathTest, PushesCurvesInTheFormsItReads) {
    lua_State* L = fixture.lua();
    for (const auto& [name, curve] : {std::pair{"preset", haylen::math::EasingCurve(haylen::math::Easing::Type::QuadOut)}, std::pair{"back", haylen::math::EasingCurve::back(haylen::math::Easing::Type::BackOut, 3.0F)}, std::pair{"elastic", haylen::math::EasingCurve::elastic(haylen::math::Easing::Type::ElasticIn, 1.5F, 0.4F)}, std::pair{"steps", haylen::math::EasingCurve::steps(4, haylen::math::Easing::StepPosition::Start)}, std::pair{"bezier", haylen::math::EasingCurve::cubicBezier(0.1F, 0.2F, 0.3F, 0.4F)}, std::pair{"points", haylen::math::EasingCurve::points({{0.0F, 0.0F}, {0.5F, 2.0F}, {1.0F, 1.0F}})}, std::pair{"custom", haylen::math::EasingCurve::custom([](float t) { return t * 0.5F; })}}) {
        lua::Stack::push(L, curve);
        lua_setglobal(L, name);
    }

    EXPECT_EQ(lua("return preset .. ' ' .. back.curve .. back.overshoot .. ' ' .. elastic.curve .. elastic.amplitude .. ' ' .. steps.steps .. steps.position"), "quadOut backOut3.0 elasticIn1.5 4start");
    EXPECT_EQ(lua("return #bezier.cubicBezier .. ' ' .. #points.points .. ' ' .. points.points[2].y .. ' ' .. m.ease(points, 0.5)"), "4 3 2.0 2.0");
    EXPECT_EQ(lua("return custom(0.5) .. ' ' .. m.ease(custom, 0.25)"), "0.25 0.125");
    EXPECT_EQ(lua("return m.ease(back, 0.5) == m.ease({curve = 'backOut', overshoot = 3}, 0.5) and m.ease(steps, 0.3) == m.ease({steps = 4, position = 'start'}, 0.3)"), "true");

    lua::Stack::push(L, haylen::math::FloatRange{2.0F, 5.0F});
    lua_setglobal(L, "range");
    EXPECT_EQ(lua("return range[1] .. ' ' .. range[2]"), "2.0 5.0");
}

// Numbers reach Lua without a negative zero, so a rectangle whose corner the engine computed as -0 prints 0.
TEST_F(MathTest, PushesNumbersWithoutANegativeZero) {
    lua_State* L = fixture.lua();
    lua::Stack::push(L, haylen::math::Rect2D{-0.0F, -0.0F, 1920.0F, 1080.0F});
    lua_setglobal(L, "visible");
    lua::Stack::push(L, -0.0);
    lua_setglobal(L, "zero");
    EXPECT_EQ(lua("return string.format('%.0f %.0f %g', visible.x, visible.y, zero)"), "0 0 0");
}

TEST_F(MathTest, RejectsCurvesWhoseValuesDoNotFit) {
    EXPECT_NE(lua("return m.ease({curve = 'quadIn', period = 0.5}, 0.5)").find("An amplitude and a period only apply to the elastic curves."), std::string::npos);
    EXPECT_NE(lua("return m.ease({curve = 'elasticOut', period = 0}, 0.5)").find("An elastic curve needs a positive period."), std::string::npos);
    EXPECT_NE(lua("return m.ease({points = {0.5}}, 0.5)").find("A points curve needs at least two points."), std::string::npos);
    EXPECT_NE(lua("return m.ease({points = {{1, 0}, {0, 1}}}, 0.5)").find("The points of a curve must be ordered by x."), std::string::npos);
    EXPECT_THROW(static_cast<void>(haylen::math::EasingCurve::custom(nullptr)), std::invalid_argument);

    // Past its last point a points curve holds the value of that point.
    EXPECT_EQ(lua("return m.ease({points = {{0, 0}, {0.5, 1}}}, 0.8)"), "1.0");
}

TEST_F(MathTest, ConstructorsAcceptEveryValueForm) {
    EXPECT_EQ(lua("return tostring(m.vec2({3, 4})) .. ' ' .. tostring(m.vec2({x = 5, y = 6}))"), "Vec2(3.0, 4.0) Vec2(5.0, 6.0)");
    EXPECT_EQ(lua("local a = m.vec2(1, 2) local b = m.vec2(a) b.x = 9 return a.x .. ' ' .. b.x"), "1.0 9.0");
    EXPECT_EQ(lua("return tostring(m.rect2d({1, 2, 3, 4})) .. ' ' .. tostring(m.rect2d({x = 5, y = 6, width = 7, height = 8}))"), "Rect2D(1.0, 2.0, 3.0, 4.0) Rect2D(5.0, 6.0, 7.0, 8.0)");
    EXPECT_EQ(lua("local a = m.rect2d(1, 2, 3, 4) local b = m.rect2d(a) b.width = 0 return a.width .. ' ' .. b.width"), "3.0 0.0");
    EXPECT_EQ(lua("return m.color({1, 0.5, 0}):toHex() .. ' ' .. m.color({r = 0, g = 0, b = 1, a = 0.5}):toHex() .. ' ' .. m.color(m.black()):toHex()"), "#FFFF8000 #800000FF #FF000000");
    EXPECT_NE(lua("return m.vec2({1})").find("Expected a number in field \"y\"."), std::string::npos);
    EXPECT_NE(lua("return m.rect2d(true)").find("Rect or table with x, y, width and height expected, got boolean"), std::string::npos);
    EXPECT_NE(lua("return m.color({1, 0})").find("Expected a number in field \"b\"."), std::string::npos);
}

TEST_F(MathTest, MeasuresCirclesAndSegments) {
    EXPECT_EQ(lua("return m.circle2d({0, 0}, 5):intersects({{8, 0}, 3}) and not m.circle2d({0, 0}, 5):intersects(m.circle2d({9, 0}, 3))"), "true");
    EXPECT_EQ(lua("return m.circle2d({0, 0}, 5):intersects(m.rect2d(4, -1, 10, 2)) and not m.circle2d({0, 0}, 5):intersects({4, 4, 10, 10})"), "true");
    EXPECT_EQ(lua("local blast = m.circle2d({10, 20}, 5) blast.radius = 6 return tostring(blast:contains({10, 26})) .. ' ' .. tostring(blast:bounds())"), "true Rect2D(4.0, 14.0, 12.0, 12.0)");
    EXPECT_EQ(lua("return tostring(m.segment2d({0, 0}, {10, 10}):intersection({start = {0, 10}, ['end'] = {10, 0}})) .. ' ' .. tostring(m.segment2d({0, 0}, {1, 0}):intersection({{0, 1}, {1, 1}}))"), "Vec2(5.0, 5.0) nil");
    EXPECT_EQ(lua("local rail = m.segment2d({0, 0}, {10, 0}) return tostring(rail:closestPoint({4, 3})) .. ' ' .. rail:distance({13, 4}) .. ' ' .. rail:length() .. ' ' .. tostring(rail['end'])"), "Vec2(4.0, 0.0) 5.0 10.0 Vec2(10.0, 0.0)");
    EXPECT_EQ(lua("return m.segment3d({0, 0, 0}, {10, 0, 0}):distance({13, 4, 0})"), "5.0");
    EXPECT_EQ(lua("return tostring(m.rect2dBounds({{3, 1}, {-2, 4}, {5, -1}})) .. ' ' .. tostring(m.rect2dBounds({}))"), "Rect2D(-2.0, -1.0, 7.0, 5.0) Rect2D(0.0, 0.0, 0.0, 0.0)");
    EXPECT_NE(lua("return m.circle2d({0, 0}, 5):intersects({radius = 5})").find("Expected a point in field \"center\"."), std::string::npos);
    EXPECT_NE(lua("return m.circle2d({0, 0}, -1)").find("A radius must be a finite number of 0 or more."), std::string::npos);
    EXPECT_NE(lua("return m.segment2d({0, 0}, {1, 0}):intersection(5)").find("Segment2D or table with start and end expected"), std::string::npos);
}

TEST_F(MathTest, AnalyzesPolygons) {
    lua("square = {{0, 0}, {10, 0}, {10, 10}, {0, 10}} dent = {{0, 0}, {10, 0}, {5, 3}, {10, 10}, {0, 10}}");
    EXPECT_EQ(lua("return m.polygonContains(square, {5, 5}) and not m.polygonContains(square, {15, 5})"), "true");
    EXPECT_EQ(lua("return m.polygonSignedArea(square) .. ' ' .. m.polygonCentroid(square).x"), "100.0 5.0");
    EXPECT_EQ(lua("local far = {{100001, 50001}, {100003, 50001}, {100003, 50003}, {100001, 50003}} return m.polygonSignedArea(far) .. ' ' .. tostring(m.polygonCentroid(far))"), "4.0 Vec2(100002.0, 50002.0)");
    EXPECT_EQ(lua("return m.polygonConvex(square) and not m.polygonConvex(dent)"), "true");
    EXPECT_EQ(lua("return #m.convexHull({{0, 0}, {10, 0}, {5, 5}, {10, 10}, {0, 10}})"), "4");
    EXPECT_EQ(lua("local t = m.triangulate(dent) return #t .. ' ' .. math.min(table.unpack(t)) .. ' ' .. math.max(table.unpack(t))"), "9 1 5");
    EXPECT_NE(lua("return m.polygonSignedArea({{0, 0}, 'x'})").find("error: "), std::string::npos);
}

TEST_F(MathTest, SamplesPoissonDisks) {
    EXPECT_EQ(lua("local points = m.poissonDisk2d({area = m.rect2d(0, 0, 200, 200), minDistance = 30, seed = 9}) return #points > 10"), "true");
    EXPECT_EQ(lua("local a = m.poissonDisk2d({area = {0, 0, 100, 100}, minDistance = 20, seed = 2}) local b = m.poissonDisk2d({area = {0, 0, 100, 100}, minDistance = 20, seed = 2}) return #a == #b and a[1] == b[1]"), "true");
    EXPECT_EQ(lua("local points = m.poissonDisk2d({area = {0, 0, 200, 200}, minDistance = 20, random = m.random(4), accept = function(p) return p.x < 100 end}) for _, p in ipairs(points) do if p.x >= 100 then return false end end return #points > 0"), "true");
    EXPECT_NE(lua("return m.poissonDisk2d({area = {0, 0, 100, 100}, minDistance = 20, accept = function() error('rejected') end})").find("rejected"), std::string::npos);
    EXPECT_EQ(lua("local options = {area = {0, 0, 200, 200}, minDistance = 20, random = m.random(4)} options.accept = function() if options.random then options.random = nil collectgarbage() end return true end local points = m.poissonDisk2d(options) local expected = m.poissonDisk2d({area = {0, 0, 200, 200}, minDistance = 20, random = m.random(4)}) return #points == #expected and points[#points] == expected[#expected]"), "true");
    EXPECT_NE(lua("return m.poissonDisk2d('area')").find("error: "), std::string::npos);
    EXPECT_NE(lua("return m.poissonDisk2d({area = {0, 0, 100, 100}, minDistance = 20, attempts = 0})").find("Poisson sampling needs between 1 and 1000 attempts."), std::string::npos);
    EXPECT_NE(lua("return m.poissonDisk2d({area = {0, 0, 100, 100}, minDistance = 20, attempts = 1073741824})").find("Poisson sampling needs between 1 and 1000 attempts."), std::string::npos);
    EXPECT_NE(lua("return m.poissonDisk2d({area = {0, 0, 100, 100}, minDistance = 10, maxDistance = 20, distance = function() return 'far' end})").find("A Poisson distance function must return a number, not string."), std::string::npos);
}

} // namespace haylen::lua::math
