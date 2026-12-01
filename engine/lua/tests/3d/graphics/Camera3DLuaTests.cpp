#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Makes 3D cameras from Lua on the headless engine and places points through them in the screen and in destinations of their own.
class Camera3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            function f(...)
                local texts = {}
                for index, value in ipairs({...}) do
                    texts[index] = string.format('%.2f', value + 0)
                end
                return table.concat(texts, ' ')
            end
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(Camera3DLuaTest, TakesItsOptionsAsProperties) {
    // clang-format off
    fixture.runLua(R"(
        camera = graphics3d.newCamera({position = m.vec3(0, 2, 5), target = m.vec3(0, 0, 0), fieldOfView = 1, nearPlane = 0.5, farPlane = 50,
            viewport = {x = 0, y = 0, width = 0.5, height = 1}, layers = 3, clear = 'depth', clearColor = {r = 0.2, g = 0.3, b = 0.4, a = 1}})
    )");
    // clang-format on

    EXPECT_EQ(lua("return camera.fieldOfView .. ' ' .. camera.nearPlane .. ' ' .. camera.farPlane .. ' ' .. camera.layers .. ' ' .. camera.clear .. ' ' .. camera.projection .. ' ' .. camera.fovAxis"), "1.0 0.5 50.0 3 depth perspective vertical");
    EXPECT_EQ(lua("return f(camera.forward.x, camera.forward.y, camera.forward.z)"), "0.00 -0.37 -0.93");
    EXPECT_EQ(lua("return camera.viewport.width .. ' ' .. tostring(camera.scissor) .. ' ' .. tostring(camera.physical) .. ' ' .. tostring(camera.obliquePlane)"), "0.5 nil nil nil");

    fixture.runLua("camera.edges = {left = -0.2} camera.physical = {focalLength = 35} camera.scissor = {x = 0, y = 0, width = 0.25, height = 0.5}");
    EXPECT_EQ(lua("return f(camera.edges.left, camera.edges.right, camera.physical.focalLength, camera.physical.sensor.y, camera.scissor.width)"), "-0.20 0.79 35.00 24.00 0.25");
    EXPECT_EQ(lua("return f(camera:verticalFieldOfView(1.5))"), "0.66");
}

// A camera takes the light of its view to the screen through AgX unless it names another curve of tone mapping or none, and refuses a curve that does not exist.
TEST_F(Camera3DLuaTest, TakesTheToneMappingOfItsView) {
    fixture.runLua("camera = graphics3d.newCamera({toneMapping = 'aces'})");
    EXPECT_EQ(lua("return graphics3d.newCamera().toneMapping .. ' ' .. camera.toneMapping"), "agx aces");

    fixture.runLua("camera.toneMapping = 'none'");
    EXPECT_EQ(lua("return camera.toneMapping"), "none");
    EXPECT_NE(lua("camera.toneMapping = 'filmic'").find("unknown value 'filmic'"), std::string::npos);
}

// A camera spreads its depth by the logarithm of the distance only when it asks for it.
TEST_F(Camera3DLuaTest, TakesLogarithmicDepthWhenItAsksForIt) {
    fixture.runLua("camera = graphics3d.newCamera({logarithmicDepth = true, farPlane = 1e7})");
    EXPECT_EQ(lua("return tostring(graphics3d.newCamera().logarithmicDepth) .. ' ' .. tostring(camera.logarithmicDepth)"), "false true");

    fixture.runLua("camera.logarithmicDepth = false");
    EXPECT_EQ(lua("return tostring(camera.logarithmicDepth)"), "false");
}

TEST_F(Camera3DLuaTest, ProjectsUnprojectsAndCastsRaysThroughADestination) {
    fixture.runLua("camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)}) area = {x = 0, y = 0, width = 100, height = 100}");

    EXPECT_EQ(lua("return f(camera:project(m.vec3(0.5, 0.5, 0.5), area))"), "59.62 40.38 4.50");
    EXPECT_EQ(lua("local point = camera:unproject(50, 50, 10, area) return f(point.x, point.y, point.z)"), "0.00 0.00 -5.00");
    EXPECT_EQ(lua("local ray = camera:ray(50, 50, area) return f(ray.direction.z, ray.origin.z)"), "-1.00 4.90");
    EXPECT_EQ(lua("local view = camera:viewArea({x = 10, y = 0, width = 200, height = 100}) return view.x .. ' ' .. view.width"), "10.0 200.0");
    EXPECT_EQ(lua("local x, y = camera:project(m.vec3(0, 0, 0)) local view = camera:viewArea() return tostring(math.abs(x - (view.x + view.width / 2)) < 0.001)"), "true");
    EXPECT_EQ(lua("local projection = camera:projectionMatrix(640, 360) return f(projection:get(1, 1) * 640 / 360)"), lua("return f(camera:projectionMatrix(360, 360):get(1, 1))"));
}

TEST_F(Camera3DLuaTest, AnswersWithClearSentencesForWrongValues) {
    fixture.runLua("camera = graphics3d.newCamera()");

    EXPECT_NE(lua("graphics3d.newCamera({fieldOfVeiw = 1})").find("Unknown option \"fieldOfVeiw\"."), std::string::npos);
    EXPECT_NE(lua("camera.fieldOfView = 4").find("The field of view of a camera must be an angle above 0 and below pi radians."), std::string::npos);
    EXPECT_NE(lua("camera.viewport = {x = 0.5, y = 0, width = 0.6, height = 1}").find("The viewport and the scissor of a camera must be parts of its destination, from 0 to 1 on each axis, with a width and a height above 0."), std::string::npos);
    EXPECT_NE(lua("camera.physical = {aperture = 0}").find("The focal length, the sensor, the aperture, the shutter time and the ISO of a physical camera must be finite numbers above 0."), std::string::npos);
    EXPECT_NE(lua("camera.projection = 'fisheye'").find("fisheye"), std::string::npos);
    EXPECT_NE(lua("camera:lookAt(camera.position)").find("A camera cannot look at its own position, so the point it looks at must lie apart from it."), std::string::npos);
}

// A screen projection faces its screen from the position of the camera, and the eyes of a stereo camera stand apart along its right axis with views of their own.
TEST_F(Camera3DLuaTest, TakesTheSamplesOfItsViewOrLeavesThemToTheDevice) {
    EXPECT_EQ(fixture.lua("local camera = graphics3d.newCamera({samples = 8}) local before = camera.samples camera.samples = nil return before .. ' ' .. tostring(camera.samples)"), "8 nil");
    EXPECT_NE(fixture.lua("graphics3d.newCamera({samples = 3})").find("The samples of a camera must be 1, 2, 4 or 8."), std::string::npos);
}

TEST_F(Camera3DLuaTest, LooksThroughScreensAndWithTwoEyes) {
    fixture.runLua("camera = graphics3d.newCamera({projection = 'screen', position = m.vec3(0.2, 0, 2), screen = {lowerLeft = m.vec3(-1, -0.5, 0), lowerRight = m.vec3(1, -0.5, 0), upperLeft = m.vec3(-1, 0.5, 0)}, stereo = {eyeSeparation = 0.1}})");
    EXPECT_EQ(lua("return f(camera.screen.lowerRight.x, camera.forward.z, camera.stereo.eyeSeparation, camera.stereo.convergence)"), "1.00 -1.00 0.10 2.00");
    EXPECT_EQ(lua("return f(camera:eyePosition('left').x, camera:eyePosition('right').x, camera:eyeViewMatrix('right'):translation().x)"), "0.15 0.25 -0.25");
    EXPECT_EQ(lua("return tostring(camera:eyeProjectionMatrix('left', 200, 100):get(1, 3) ~= camera:eyeProjectionMatrix('right', 200, 100):get(1, 3))"), "true");
    EXPECT_EQ(lua("local before = camera.stereo.layout .. ' ' .. tostring(camera.stereo.swapEyes) camera.stereo = {layout = 'interlacedLines', swapEyes = true} return before .. ' ' .. camera.stereo.layout .. ' ' .. tostring(camera.stereo.swapEyes)"), "sideBySide false interlacedLines true");

    fixture.runLua("camera.stereo = nil");
    EXPECT_EQ(lua("return tostring(camera.stereo)"), "nil");
    EXPECT_NE(lua("camera:eyePosition('left')").find("The camera has no stereo."), std::string::npos);
    EXPECT_NE(lua("camera.stereo = {eyeSeparation = -1}").find("The eye separation and the convergence of a stereo camera must be finite numbers of meters above 0."), std::string::npos);
    EXPECT_NE(lua("camera.screen = {upperLeft = m.vec3(0, 1, 0)}").find("must be finite points of a rectangle"), std::string::npos);
    EXPECT_NE(lua("camera.stereo = {eyes = 2}").find("Unknown option \"eyes\"."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
