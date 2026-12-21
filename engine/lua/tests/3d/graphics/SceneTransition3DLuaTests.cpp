#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// The scene transitions of 3D from Lua on the headless engine, which `haylen.scene` names as it names the effects of 2D.
class SceneTransition3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            scene = require('haylen.scene')
            graphics3d = require('haylen.graphics3d')
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            world:add({mesh = graphics3d.newMesh(graphics3d.primitives.box()), materials = {graphics3d.newMaterial()}})
            camera = graphics3d.newCamera({position = m.vec3(0, 1, 4)})
            function make()
                return {render = function() graphics3d.render(world, camera) end}
            end
            scene.push(make())
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
        fixture.frames(1);
    }

    test::LuaFixture fixture;
};

// Each transition of 3D plays a change between two scenes of 3D to its end with the color of its edge.
TEST_F(SceneTransition3DLuaTest, PlaysEveryTransitionOf3DBetweenScenesOf3D) {
    for (const char* effect : {"depthBlend", "depthWipe", "depthDissolve"}) {
        fixture.runLua(std::string("done = nil require('haylen.events').on('sceneEnterTransitionFinished', function() done = true end, {once = true}) scene.replace(make(), {effect = '") + effect + "', duration = 0.5, color = '#FFB040'})");
        fixture.frames(8, 0.1);
        EXPECT_EQ(fixture.lua("return tostring(done) .. ' ' .. tostring(scene.transitioning())"), "true false") << effect;
    }

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

} // namespace haylen::lua::graphics3d
