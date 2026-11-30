#include <gtest/gtest.h>

#include <string>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Draws render worlds through cameras from the render hook of a scene in Lua, on the headless engine.
class Renderer3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            graphics3d = require('haylen.graphics3d')
            mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
            world = graphics3d.newRenderWorld()
            near = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
            behind = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}, transform = m.compose({0, 0, 20})})
            camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Runs the Lua body inside the render hook of a scene for one frame and returns the first error, or `nil`.
    std::string render(const std::string& body) {
        lua("require('haylen.scene').clear() renderError = nil require('haylen.scene').push({render = function() local ok, message = pcall(function() " + body + " end) if not ok then renderError = message end end})");
        fixture.frames(1);
        return lua("return tostring(renderError)");
    }

    [[nodiscard]] const haylen::graphics3d::Renderer3D::Stats& getStats() {
        return fixture.engine().getPlugin<haylen::plugins::Graphics3DPlugin>().getRenderer().getStats();
    }

    test::LuaFixture fixture;
};

TEST_F(Renderer3DLuaTest, DrawsWorldsThroughCamerasInTheRenderHook) {
    EXPECT_EQ(render("graphics3d.render(world, camera) graphics3d.render(world, camera, {order = 2})"), "nil");
    EXPECT_EQ(getStats().views, 2U);
    EXPECT_EQ(getStats().instances, 2U);
    EXPECT_EQ(getStats().culled, 2U);
}

TEST_F(Renderer3DLuaTest, AnswersWithClearSentencesForWrongCalls) {
    EXPECT_NE(render("graphics3d.render(world, camera, {orderr = 1})").find("Unknown option \"orderr\"."), std::string::npos);
    EXPECT_NE(render("graphics3d.render(camera, world)").find("haylen.RenderWorld3D"), std::string::npos);
    EXPECT_NE(render("camera.fieldOfView = 0 graphics3d.render(world, camera)").find("field of view"), std::string::npos);
    EXPECT_NE(lua("graphics3d.render(world, camera)").find("A 3D view draws only while the frame draws, such as in the render hook of a scene."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
