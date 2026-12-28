#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

class VectorTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(VectorTest, MakesVec3FromNumbersTablesAndCopies) {
    EXPECT_EQ(lua("return tostring(m.vec3())"), "Vec3(0.0, 0.0, 0.0)");
    EXPECT_EQ(lua("return tostring(m.vec3(1, 2, 3))"), "Vec3(1.0, 2.0, 3.0)");
    EXPECT_EQ(lua("return tostring(m.vec3({x = 4, y = 5, z = 6}) + {1, 1, 1})"), "Vec3(5.0, 6.0, 7.0)");
    EXPECT_EQ(lua("local a = m.vec3(1, 2, 3) local b = m.vec3(a) b.z = 9 return a.z .. ' ' .. b.z"), "3.0 9.0");
    EXPECT_EQ(lua("return m.vec3(1, 2, 3):unpack()"), "1.0");
    EXPECT_EQ(lua("local x, y, z = m.vec3(1, 2, 3):unpack() return x + y + z"), "6.0");
    EXPECT_NE(lua("return m.vec3({x = 1, y = 2})").find("Expected a number in field \"z\"."), std::string::npos);
    EXPECT_NE(lua("return m.vec3(1, 2, 3):dot(5)").find("Vec3 or table with x, y and z expected, got number"), std::string::npos);
    EXPECT_NE(lua("return m.vec3().w").find("The type \"haylen.Vec3\" has no member \"w\"."), std::string::npos);
}

TEST_F(VectorTest, AppliesOperatorsThatReturnNewValues) {
    EXPECT_EQ(lua("return tostring(m.vec3(1, 2, 3) - {1, 1, 1})"), "Vec3(0.0, 1.0, 2.0)");
    EXPECT_EQ(lua("return tostring(2 * m.vec3(1, 2, 3) * m.vec3(1, 0.5, 2))"), "Vec3(2.0, 2.0, 12.0)");
    EXPECT_EQ(lua("return tostring(m.vec3(2, 4, 8) / 2) .. ' ' .. tostring(m.vec3(2, 4, 8) / {2, 4, 8})"), "Vec3(1.0, 2.0, 4.0) Vec3(1.0, 1.0, 1.0)");
    EXPECT_EQ(lua("return tostring(-m.vec3(1, -2, 3))"), "Vec3(-1.0, 2.0, -3.0)");
    EXPECT_EQ(lua("return m.vec3(1, 2, 3) == m.vec3(1, 2, 3) and m.vec3(1, 2, 3) ~= m.vec3(3, 2, 1)"), "true");
    EXPECT_EQ(lua("local a = m.vec3(1, 2, 3) local b = a + {0, 0, 0} b.x = 7 return a.x"), "1.0");
}

TEST_F(VectorTest, MeasuresAndCombinesVec3) {
    EXPECT_EQ(lua("local v = m.vec3(2, 3, 6) return v:length() .. ' ' .. v:lengthSquared()"), "7.0 49.0");
    EXPECT_EQ(lua("return tostring(m.right():cross(m.up())) .. ' ' .. tostring(m.forward())"), "Vec3(0.0, 0.0, 1.0) Vec3(0.0, 0.0, -1.0)");
    EXPECT_EQ(lua("return m.vec3(1, 2, 3):dot({4, 5, 6}) .. ' ' .. m.vec3():distance({2, 3, 6}) .. ' ' .. m.vec3():distanceSquared({1, 1, 1})"), "32.0 7.0 3.0");
    EXPECT_EQ(lua("return tostring(m.vec3(0, 0, 5):normalized())"), "Vec3(0.0, 0.0, 1.0)");
    EXPECT_EQ(lua("return tostring(m.vec3(3, 4, 5):project({0, 2, 0})) .. ' ' .. tostring(m.vec3(3, 4, 5):projectOnPlane(m.up()))"), "Vec3(0.0, 4.0, 0.0) Vec3(3.0, 0.0, 5.0)");
    EXPECT_EQ(lua("return tostring(m.vec3(1, -1, 0):reflect(m.up()))"), "Vec3(1.0, 1.0, 0.0)");
    EXPECT_EQ(lua("local d = m.vec3(1, -1, 0):normalized() return m.approximately(d:refract(m.up(), 1):dot(d), 1) and d:refract(m.up(), 1.5) == nil"), "true");
    EXPECT_EQ(lua("return tostring(m.vec3(0, 0, 0):lerp({10, 20, 30}, 0.5)) .. ' ' .. tostring(m.vec3(1, 5, 0):min({2, 3, -1})) .. ' ' .. tostring(m.vec3(1, 5, 0):max({2, 3, -1}))"), "Vec3(5.0, 10.0, 15.0) Vec3(1.0, 3.0, -1.0) Vec3(2.0, 5.0, 0.0)");
    EXPECT_EQ(lua("return tostring(m.vec3(1, 2, 3):approximately({1.000001, 2, 3})) .. ' ' .. tostring(m.vec3(1, 2, 3):approximately({1.1, 2, 3}, 0.2)) .. ' ' .. tostring(m.vec3(1, 2, 3):approximately({1.1, 2, 3}))"), "true true false");
    EXPECT_EQ(lua("return tostring(m.vec3():isZero()) .. ' ' .. tostring(m.vec3(1 / 0, 0, 0):isFinite())"), "true false");
}

TEST_F(VectorTest, RaisesClearErrorsForVectorsWithoutDirection) {
    EXPECT_NE(lua("return m.vec3():normalized()").find("The vector has no direction, because its length is zero."), std::string::npos);
    EXPECT_NE(lua("return m.vec3(0 / 0, 1, 0):normalized()").find("The vector has no direction, because one of its components is not a finite number."), std::string::npos);
    EXPECT_NE(lua("return m.vec3(1, 2, 3):project({0, 0, 0})").find("A vector projects only onto a vector with a direction, and this one has a zero or infinite length."), std::string::npos);
    EXPECT_NE(lua("return m.vec4():normalized()").find("The vector has no direction, because its length is zero."), std::string::npos);
}

TEST_F(VectorTest, KeepsPlacesFarAwayInDVec3) {
    EXPECT_EQ(lua("local far = m.dvec3(4000000000.125, 0, -7) return tostring((far - {4000000000, 0, -8}):toVec3())"), "Vec3(0.125, 0.0, 1.0)");
    EXPECT_EQ(lua("local far = m.dvec3({x = 4000000000, y = 1, z = 2}) + m.vec3(0.125, 0, 0) local x = far:unpack() return x == 4000000000.125 and far == m.dvec3(4000000000.125, 1, 2)"), "true");
    EXPECT_EQ(lua("local p = m.dvec3(1, 2, 3) p.x = 4000000000.5 return tostring(p * 2) .. ' ' .. tostring(-p) .. ' ' .. tostring(0.5 * p)"), "DVec3(8000000001.0, 4.0, 6.0) DVec3(-4000000000.5, -2.0, -3.0) DVec3(2000000000.25, 1.0, 1.5)");
    EXPECT_EQ(lua("return m.dvec3(2, 3, 6):length() .. ' ' .. m.dvec3(4000000000, 0, 0):distance({4000000000.5, 0, 0}) .. ' ' .. tostring(m.dvec3():isZero()) .. ' ' .. tostring(m.dvec3(1 / 0, 0, 0):isFinite())"), "7.0 0.5 true false");
    EXPECT_EQ(lua("local offset = m.dvec3(4096, 0, -8192) return tostring(offset:rebase({4100, 2, -8190})) .. ' ' .. tostring(offset:rebase(m.compose({4100, 2, -8190})):translation()) .. ' ' .. offset:rebase(m.plane3dFromPoint({1, 0, 0}, {4100, 0, 0})).distance"), "Vec3(4.0, 2.0, 2.0) Vec3(4.0, 2.0, 2.0) 4.0");
    EXPECT_EQ(lua("local side = m.dvec3(3000000, 0, 1) return side:dot({3000000, 0, -1}) == 8999999999999 and tostring(side:cross({0, 1, 0}))"), "DVec3(-1.0, 0.0, 3000000.0)");
    EXPECT_NE(lua("return m.dvec3('far')").find("DVec3, Vec3 or table with x, y and z expected, got string"), std::string::npos);
}

TEST_F(VectorTest, WorksWithVec4) {
    EXPECT_EQ(lua("return tostring(m.vec4()) .. ' ' .. tostring(m.vec4(1, 2, 3, 4))"), "Vec4(0.0, 0.0, 0.0, 0.0) Vec4(1.0, 2.0, 3.0, 4.0)");
    EXPECT_EQ(lua("return tostring(m.vec4({1, 2, 3, 4})) .. ' ' .. tostring(m.vec4(m.vec3(1, 2, 3), 1)) .. ' ' .. tostring(m.vec4({1, 2, 3}, 0))"), "Vec4(1.0, 2.0, 3.0, 4.0) Vec4(1.0, 2.0, 3.0, 1.0) Vec4(1.0, 2.0, 3.0, 0.0)");
    EXPECT_EQ(lua("local v = m.vec4(1, 2, 3, 4) return tostring(v:xyz()) .. ' ' .. v.w .. ' ' .. v:dot({1, 1, 1, 1})"), "Vec3(1.0, 2.0, 3.0) 4.0 10.0");
    EXPECT_EQ(lua("return m.vec4(1, 1, 1, 1):length() .. ' ' .. tostring(m.vec4(0, 0, 0, 3):normalized())"), "2.0 Vec4(0.0, 0.0, 0.0, 1.0)");
    EXPECT_EQ(lua("return tostring((m.vec4(1, 2, 3, 4) + {1, 1, 1, 1}) * 2 - m.vec4(4, 6, 8, 10))"), "Vec4(0.0, 0.0, 0.0, 0.0)");
    EXPECT_EQ(lua("return tostring(m.vec4():lerp({2, 4, 6, 8}, 0.5)) .. ' ' .. tostring(m.vec4(1, 2, 3, 4):approximately({1, 2, 3, 4.000001}))"), "Vec4(1.0, 2.0, 3.0, 4.0) true");
    EXPECT_NE(lua("return m.vec4({1, 2, 3})").find("Expected a number in field \"w\"."), std::string::npos);
}

} // namespace haylen::lua::math
