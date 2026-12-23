#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::math {

class Geometry3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("m = require('haylen.math')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(Geometry3DTest, CastsRaysAgainstEveryShape) {
    EXPECT_EQ(lua("local ray = m.ray3d({0, 10, 0}, {0, -2, 0}) local hit = ray:cast(m.triangle3d({-1, 0, 1}, {1, 0, 1}, {0, 0, -1})) return hit.distance .. ' ' .. tostring(hit.point) .. ' ' .. tostring(hit.normal)"), "10.0 Vec3(0.0, 0.0, 0.0) Vec3(0.0, 1.0, 0.0)");
    EXPECT_EQ(lua("local ray = m.ray3dBetween({-5, 0, 0}, {5, 0, 0}) local hit = ray:cast(m.box3d({-1, -1, -1}, {1, 1, 1})) return hit.distance .. ' ' .. string.format('%.2f', hit.fraction) .. ' ' .. tostring(hit.normal) .. ' ' .. ray:fractionAt(5) .. ' ' .. m.ray3d({0, 0, 0}, m.right()):fractionAt(5)"), "4.0 0.40 Vec3(-1.0, 0.0, 0.0) 0.5 0.0");
    EXPECT_EQ(lua("local ray = m.ray3d({0, 0, 10}, m.forward()) return ray:cast(m.sphere3d({0, 0, 0}, 2)).distance .. ' ' .. ray:cast(m.plane3d({0, 0, 1}, -3)).distance .. ' ' .. ray:cast(m.capsule3d({0, -1, 0}, {0, 1, 0}, 0.5)).distance"), "8.0 13.0 9.5");
    EXPECT_EQ(lua("local ray = m.ray3d({0, 0, 10}, m.forward()) return m.approximately(ray:cast(m.obb3d({0, 0, 0}, m.fromAxisAngle(m.up(), m.pi / 4), {1, 1, 1})).distance, 10 - math.sqrt(2), 0.0001)"), "true");
    EXPECT_EQ(lua("local ray = m.ray3d({0, 0, 10}, m.forward(), 5) return tostring(ray:cast(m.sphere3d({0, 0, 0}, 2))) .. ' ' .. tostring(ray:endPoint()) .. ' ' .. tostring(ray:at(2))"), "nil Vec3(0.0, 0.0, 5.0) Vec3(0.0, 0.0, 8.0)");
    EXPECT_EQ(lua("local hit = m.ray3d({0, 0, 0}, m.right()):cast(m.box3d({-1, -1, -1}, {1, 1, 1})) return hit.distance .. ' ' .. tostring(hit.normal:isZero())"), "0.0 true");
    EXPECT_NE(lua("return m.ray3d({0, 0, 0}, m.right()):cast(m.vec3())").find("A ray casts against a Triangle3D, a Box3D, an Obb3D, a Sphere3D, a Plane3D or a Capsule3D, not a userdata."), std::string::npos);
    EXPECT_NE(lua("local ray = m.ray3d({0, 0, 0}, m.right()) ray.direction = {2, 0, 0}").find("The direction of a ray must have a length of one. Make the ray with \"ray3d\" of \"haylen.math\", which scales its direction."), std::string::npos);
    EXPECT_NE(lua("return m.ray3d({0, 0, 0}, {0, 0, 0})").find("The vector has no direction, because its length is zero."), std::string::npos);
}

TEST_F(Geometry3DTest, CastsTheRayUnderAPointOfTheView) {
    lua("view = m.lookAt({0, 2, 10}, {0, 2, 0})");
    EXPECT_EQ(lua("local ray = m.ray3dFromView(m.perspective({nearPlane = 0.5}) * view, {0, 0}) return tostring(ray.origin:approximately({0, 2, 9.5})) .. ' ' .. tostring(ray.direction:approximately(m.forward())) .. ' ' .. tostring(ray.length == math.huge)"), "true true true");
    EXPECT_EQ(lua("local options = {depthRange = 'negativeOneToOne', reversedDepth = false} local camera = m.perspective({nearPlane = 0.5, farPlane = 50, depthRange = 'negativeOneToOne', reversedDepth = false}) * view local point = camera:apply({3, 1, -4}) local ray = m.ray3dFromView(camera, m.vec2(point.x, point.y), options) return ray:cast(m.sphere3d({3, 1, -4}, 0.1)) ~= nil"), "true");
    EXPECT_NE(lua("m.ray3dFromView(view, {0, 0}, {reversed = true})").find("Unknown option \"reversed\"."), std::string::npos);
    EXPECT_NE(lua("m.ray3dFromView(m.mat4(1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1), {0, 0})").find("The matrix has no inverse"), std::string::npos);
}

TEST_F(Geometry3DTest, MeasuresAndCombinesShapes) {
    EXPECT_EQ(lua("local box = m.box3dFromCenter({1, 2, 3}, {2, 4, 6}) return tostring(box.min) .. ' ' .. tostring(box:center()) .. ' ' .. tostring(box:halfExtents())"), "Vec3(0.0, 0.0, 0.0) Vec3(1.0, 2.0, 3.0) Vec3(1.0, 2.0, 3.0)");
    EXPECT_EQ(lua("local box = m.box3d({0, 0, 0}, {2, 2, 2}) return tostring(box:contains({1, 1, 1})) .. ' ' .. tostring(box:contains(m.box3d({0, 0, 0}, {3, 1, 1}))) .. ' ' .. tostring(box:intersects(m.box3d({2, 2, 2}, {3, 3, 3}))) .. ' ' .. tostring(box:intersects(m.sphere3d({4, 1, 1}, 1)))"), "true false true false");
    EXPECT_EQ(lua("local box = m.box3d({0, 0, 0}, {1, 1, 1}):merged({-1, 2, 0}) return tostring(box.min) .. ' ' .. tostring(box.max) .. ' ' .. tostring(box:merged(m.box3d({0, 0, 0}, {5, 5, 5})).max) .. ' ' .. tostring(box:expanded(1):size())"), "Vec3(-1.0, 0.0, 0.0) Vec3(1.0, 2.0, 1.0) Vec3(5.0, 5.0, 5.0) Vec3(4.0, 4.0, 3.0)");
    EXPECT_EQ(lua("local box = m.box3d({0, 0, 0}, {2, 1, 1}):transformed(m.compose({10, 0, 0}, m.fromAxisAngle(m.up(), m.halfPi))) return box.min:approximately({10, 0, -2}) and box.max:approximately({11, 1, 0}) and m.box3dBounds({{1, 2, 3}, {-1, 5, 0}}) == m.box3d({-1, 2, 0}, {1, 5, 3})"), "true");
    EXPECT_EQ(lua("local box = m.box3d({0, 0, 0}, {1, 1, 1}) return tostring(box:intersects(m.triangle3d({-1, 0.5, -1}, {-1, 0.5, 2}, {2, 0.5, -1}))) .. ' ' .. tostring(box:intersects(m.triangle3d({-1, 1.1, -1}, {-1, 1.1, 2}, {2, 1.1, -1})))"), "true false");
    EXPECT_EQ(lua("local s = m.sphere3d({0, 0, 0}, 1) return tostring(s:contains({0.5, 0, 0})) .. ' ' .. tostring(s:intersects(m.sphere3d({1.5, 0, 0}, 0.6))) .. ' ' .. tostring(s:bounds().max)"), "true true Vec3(1.0, 1.0, 1.0)");
    EXPECT_EQ(lua("local a = m.obb3d({0, 0, 0}, nil, {1, 1, 1}) local b = m.obb3d({2.3, 0, 0}, m.fromAxisAngle(m.up(), m.pi / 4), {1, 1, 1}) return tostring(a:intersects(b)) .. ' ' .. tostring(a:closestPoint({5, 0.5, -7})) .. ' ' .. tostring(a:contains({0.5, 0.5, 0.5}))"), "true Vec3(1.0, 0.5, -1.0) true");
    EXPECT_EQ(lua("local o = m.obb3dFromTransform(m.box3d({-1, -1, -1}, {1, 1, 1}), m.transform3d({5, 0, 0}, nil, {-2, 1, 1})) return tostring(o.halfExtents) .. ' ' .. tostring(o:bounds().min)"), "Vec3(2.0, 1.0, 1.0) Vec3(3.0, -1.0, -1.0)");
    EXPECT_EQ(lua("local c = m.capsule3d({0, 0, 0}, {0, 2, 0}, 0.5) return tostring(c:contains({0.4, 1, 0})) .. ' ' .. tostring(c:axis():length()) .. ' ' .. tostring(c:bounds().max)"), "true 2.0 Vec3(0.5, 2.5, 0.5)");
    EXPECT_EQ(lua("local t = m.triangle3d({0, 0, 0}, {4, 0, 0}, {0, 0, -4}) return t:area() .. ' ' .. tostring(t:normal()) .. ' ' .. tostring(t:closestPoint({1, 5, -1})) .. ' ' .. tostring(t:barycentric({1, 5, -2}))"), "8.0 Vec3(0.0, 1.0, 0.0) Vec3(1.0, 0.0, -1.0) Vec3(0.25, 0.25, 0.5)");
    EXPECT_EQ(lua("local a, b = m.segment3d({0, 0, 0}, {10, 0, 0}):closestPoints(m.segment3d({5, 3, -1}, {5, 3, 1})) return tostring(a) .. ' ' .. tostring(b) .. ' ' .. tostring(m.segment3d({0, 0, 0}, {10, 0, 0}):closestPoint({-4, 1, 0}))"), "Vec3(5.0, 0.0, 0.0) Vec3(5.0, 3.0, 0.0) Vec3(0.0, 0.0, 0.0)");
    EXPECT_NE(lua("return m.sphere3d({0, 0, 0}, -1)").find("A radius must be a finite number of 0 or more."), std::string::npos);
    EXPECT_NE(lua("return m.triangle3d({0, 0, 0}, {1, 1, 1}, {2, 2, 2}):normal()").find("The triangle has no area, so it has no normal."), std::string::npos);
    EXPECT_NE(lua("return m.box3dBounds({})").find("The bounds of points need at least one point."), std::string::npos);
    EXPECT_NE(lua("return m.box3d({0, 0, 0}, {1, 1, 1}):transformed(m.perspective())").find("A box is placed only by an affine matrix, whose last row is 0, 0, 0 and 1."), std::string::npos);
}

TEST_F(Geometry3DTest, CullsWithTheFrustumOfACamera) {
    fixture.runLua("frustum = m.frustum3d(m.perspective({nearPlane = 0.5, farPlane = 100}) * m.lookAt({0, 0, 10}, {0, 0, 0}))");
    EXPECT_EQ(lua("return #frustum:planes() .. ' ' .. tostring(frustum:contains({0, 0, 0})) .. ' ' .. tostring(frustum:contains({0, 0, 20}))"), "6 true false");
    EXPECT_EQ(lua("return frustum:classify(m.sphere3d({0, 0, 0}, 1)) .. ' ' .. frustum:classify(m.sphere3d({0, 0, 9.5}, 1)) .. ' ' .. frustum:classify(m.box3dFromCenter({0, 0, -200}, {1, 1, 1}))"), "inside intersecting outside");
    EXPECT_EQ(lua("return #m.frustum3d(m.perspective({nearPlane = 0.5}) * m.lookAt({0, 0, 10}, {0, 0, 0})):planes()"), "5");
    EXPECT_EQ(lua("local f = m.frustum3d(m.perspective({nearPlane = 1, farPlane = 10, depthRange = 'negativeOneToOne', reversedDepth = false}), 'negativeOneToOne') return tostring(f:contains({0, 0, -5})) .. ' ' .. tostring(f:contains({0, 0, -0.5}))"), "true false");
    EXPECT_EQ(lua("local boxes = {m.box3dFromCenter({0, 0, 0}, {1, 1, 1}), m.box3dFromCenter({0, 0, -200}, {1, 1, 1}), m.box3dFromCenter({0, 0, 9.5}, {2, 2, 2}), m.box3dFromCenter({500, 0, 0}, {1, 1, 1})} return table.concat(frustum:cull(boxes), ',') .. ' ' .. #frustum:cull({})"), "1,3 0");
    EXPECT_EQ(lua("return #frustum:cull({m.box3dFromCenter({0, 0, 9.55}, {0.1, 0.1, 0.1})}, 0.2)"), "1");
}

} // namespace haylen::lua::math
