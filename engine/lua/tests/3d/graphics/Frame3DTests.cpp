#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Plays a frame of a scene in Lua that steps a physics world, moves the camera of its view with a body that also holds the listener, and draws a 3D view, a canvas of a render target, a canvas of the screen and a GUI, with a component that writes when each phase runs.
class Frame3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            audio = require('haylen.audio')
            graphics = require('haylen.graphics')
            graphics2d = require('haylen.graphics2d')
            graphics3d = require('haylen.graphics3d')
            nodes = require('haylen.nodes')
            nodes3d = require('haylen.nodes3d')
            physics3d = require('haylen.physics3d')
            scene = require('haylen.scene')
            ui = require('haylen.ui')

            steps = {}
            function note(step)
                steps[#steps + 1] = step
            end

            nodes.addComponentType({name = 'probe', dimensions = {3}, phases = {'fixedUpdate', 'update', 'lateUpdate', 'afterTransforms'}, run = function(list, seconds, phase)
                note('components.' .. phase)
            end}, {owner = steps})

            Fall = {}

            -- The node takes its listener before its body, so the order of the components never decides what the listener hears.
            function Fall.load(self)
                local world = scene.world(self)
                self.physics = physics3d.world(world)
                self.view = graphics3d.renderWorld(world)
                self.crate = nodes3d.tree(world):add({name = 'crate', position = m.vec3(0, 40, 0)})
                self.crate:addComponent('listener3d')
                self.crate:addComponent('probe')
                self.crate:addComponent('body3d', {shape = 'box', size = m.vec3(1, 1, 1)})
                local shape = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
                graphics3d.setMesh(self.crate:addComponent('mesh3d'), shape, {graphics3d.newMaterial()})
                self.view:addLight({type = 'directional', direction = m.vec3(0, -1, -1), castsShadows = true})
                self.camera = graphics3d.newCamera({position = m.vec3(0, 40, 5)})
                self.camera.effects = {'ambientOcclusion'}
                self.camera.post = {effects = {'bloom'}}
                self.map = graphics.newRenderTarget(32, 32)
                self.mapCamera = graphics2d.newCamera()
                ui.mount(ui.label{text = 'Falling'}, {owner = self})
            end

            function Fall.fixedUpdate(self, seconds)
                note('scene.fixedUpdate')
                self.physics:step(seconds)
            end

            function Fall.update(self)
                note('scene.update')
                self.before = self.crate.worldPosition.y
            end

            function Fall.lateUpdate(self)
                note('scene.lateUpdate')
                self.after = self.crate.worldPosition.y
                self.camera.position = self.crate.worldPosition + m.vec3(0, 0, 5)
            end

            function Fall.render(self)
                note('scene.render')
                self.heard = audio.listener().position.y
                graphics3d.render(self.view, self.camera)
                graphics2d.beginTarget(self.map, self.mapCamera)
                graphics2d.drawRect({0, 0, 8, 8}, '#FFFFFF')
                graphics2d.beginScreen()
                graphics2d.drawRect({0, 0, 8, 8}, '#FFFFFF')
            end

            function Fall.ui()
                note('scene.ui')
            end

            fall = {load = Fall.load, fixedUpdate = Fall.fixedUpdate, update = Fall.update, lateUpdate = Fall.lateUpdate, render = Fall.render, ui = Fall.ui}
            scene.replace(fall)
        )");
        // clang-format on
        fixture.frames(kWarmUpFrames);
        fixture.runLua("for index = #steps, 1, -1 do steps[index] = nil end");
        fixture.frames(1);
        ASSERT_EQ(fixture.engine().getError(), nullptr);
    }

    // The frames that load the scene, build its body and let the pipelines of the view be ready.
    static constexpr int kWarmUpFrames = 6;

    // Where the first pass of the last frame stands whose debug groups start with the group, or the count of its passes when none does.
    [[nodiscard]] std::size_t findPass(std::string_view group) {
        const std::vector<gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
        return static_cast<std::size_t>(std::ranges::find_if(passes, [group](const gpu::NullDevice::PassRecord& pass) { return pass.groups.starts_with(group); }) - passes.begin());
    }

    test::LuaFixture fixture;
};

// The scene steps the physics before the components of the step, the components update before the scene, the bodies move their nodes before the scene updates late, and what follows a node runs after that and before anything draws.
TEST_F(Frame3DTest, RunsThePhysicsTheSceneAndTheComponentsInTheirOrder) {
    EXPECT_EQ(fixture.lua("return table.concat(steps, ' ')"), "scene.fixedUpdate components.fixedUpdate components.update scene.update components.lateUpdate scene.lateUpdate components.afterTransforms scene.render scene.ui");
}

// A body that falls shows, holds the camera and is heard at one place in a frame, the place that the step of the frame gave it.
TEST_F(Frame3DTest, FollowsABodyWhereItIsInTheSameFrame) {
    EXPECT_EQ(fixture.lua("return tostring(fall.after < fall.before)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(fall.after == fall.crate.worldPosition.y)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(fall.heard == fall.after)"), "true");
}

// The view of 3D draws its shadows, its G-buffer, its effects, its surfaces and its image, then the canvas of the render target draws, and one pass of the screen puts the image of the view, the canvas and the GUI over each other.
TEST_F(Frame3DTest, DrawsTheViewTheCanvasesAndTheGuiInTheirOrder) {
    const std::vector<gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
    std::size_t last = 0;
    for (const std::string_view group : {"haylen-view3d/haylen-shadows3d", "haylen-view3d/haylen-gbuffer3d", "haylen-view3d/haylen-effects3d", "haylen-view3d/haylen-surfaces3d", "haylen-view3d/haylen-post3d", "haylen-canvas2d", "haylen-screen"}) {
        const std::size_t place = findPass(group);
        ASSERT_LT(place, passes.size()) << group;
        EXPECT_GE(place, last) << group;
        last = place;
    }

    EXPECT_EQ(last, passes.size() - 1);
    EXPECT_TRUE(passes.back().swapchain);
    EXPECT_GE(passes.back().draws, 3);
}

} // namespace haylen::lua::graphics3d
