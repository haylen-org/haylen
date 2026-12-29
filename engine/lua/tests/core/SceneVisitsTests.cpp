#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

class SceneVisitsTest : public ::testing::Test {
  protected:
    // Plays the scene `Level` from its start to its end as often as the count says.
    void visit(int count) {
        for (int index = 0; index < count; ++index) {
            fixture.runLua("scene.push(Level())");
            fixture.frames(4);
            fixture.runLua("scene.pop()");
            fixture.frames(4);
        }
    }

    // Lets go of what nothing holds, whose GPU objects go with the end of a frame.
    void collect() {
        fixture.runLua("collectgarbage() collectgarbage()");
        fixture.frames(2);
    }

    test::LuaFixture fixture;
};

// An app that goes from scene to scene for an hour holds what one scene needs. The scene here listens to all that it makes with functions that refer to it and names no owner, as most scripts do, and each of them would keep the whole scene if its object did not own it.
TEST_F(SceneVisitsTest, KeepsNothingOfTheScenesThatEnded) {
    // clang-format off
    fixture.runLua(R"(
        ai, debug, haylen = require('haylen.ai'), require('haylen.debug'), require('haylen')
        animation2d, graphics2d = require('haylen.animation2d'), require('haylen.graphics2d')
        graphics, physics2d, physics3d = require('haylen.graphics'), require('haylen.physics2d'), require('haylen.physics3d')
        scene, text, timer = require('haylen.scene'), require('haylen.text'), require('haylen.timer')
        tween, ui = require('haylen.tween'), require('haylen.ui')

        Level = haylen.class('Level')

        function Level:enter()
            self.heard = 0
            local function hear() self.heard = self.heard + 1 end
            self.flat = physics2d.world(scene.world(self))
            self.flat:addBody({shape = physics2d.newCircle(10)})
            self.flat:on('bodySleep', hear)
            self.flat:addStepHook('before', hear)
            self.deep = physics3d.world(scene.world(self))
            self.deep:on('bodySleep', hear)
            self.deep:addStepHook('before', hear)
            self.mind = ai.newStateMachine({calm = {}})
            self.mind:on('stateChanged', hear)
            self.senses = ai.newPerception()
            self.senses:on('lost', hear)
            self.picture = graphics.newRenderTarget(64, 64)
            self.hero = animation2d.newSpriteAnimator(graphics2d.newSprite(self.picture.texture))
            self.hero:on('complete', hear)
            self.words = text.newBuffer('Level')
            self.words:on('change', hear)
            self.words:replace(0, 0, 'First ')
            self.settings = ui.newModel({volume = 1})
            self.settings:on('change', hear)
            self.gui = ui.mount(ui.button{text = 'Leave', onClick = hear}, {owner = self, model = self.settings})
            timer.every(0.01, hear, {owner = self})
            tween.to(self, 10, {heard = 1000}, {owner = self})
        end

        function Level:update(dt)
            self.flat:step(dt)
            self.deep:step(dt)
            steps = self.heard
        end

        function census()
            local stats, held = debug.stats(), {}
            for name, value in pairs(stats.objects) do held['object ' .. name] = value.alive end
            for name, value in pairs(stats.counts) do held['count ' .. name] = value end
            for name, value in pairs(stats.pools) do held['pool ' .. name] = value.used end
            return held
        end

        function growth(first, last)
            local grown = {}
            for name, value in pairs(last) do
                local before = first[name] or 0
                if value > before then grown[#grown + 1] = string.format('%s from %d to %d', name, before, value) end
            end
            table.sort(grown)
            return table.concat(grown, ', ')
        end
    )");
    // clang-format on

    // The first visit warms up what the app keeps for good, such as the programs that draw the scene.
    visit(1);
    collect();
    fixture.runLua("first = census()");
    EXPECT_EQ(fixture.lua("return tostring(steps >= 4)"), "true");
    visit(3);
    collect();
    EXPECT_EQ(fixture.lua("return growth(first, census())"), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Both changes play the same effect, which draws the scenes into images of its own, so the two counts differ only by what the gallery held. The generational mode of the collector of Lua never frees an object that lived through two of its small collections, so the gallery holds its pictures for that long before it leaves.
TEST_F(SceneVisitsTest, FreesWhatAReplacedSceneHeldBeforeTheNextOneLoads) {
    // clang-format off
    fixture.runLua(R"(
        debug, graphics, scene = require('haylen.debug'), require('haylen.graphics'), require('haylen.scene')
        function alive() return debug.stats().objects.RenderTarget.alive end
        gallery = {pictures = {}, load = function(self)
            before = alive()
            for index = 1, 5 do self.pictures[index] = graphics.newRenderTarget(64, 64) end
            shown = alive() - before
        end}
        game = {load = function() left = alive() - before end}
        scene.push({})
        scene.replace(gallery, {duration = 0.1})
    )");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(scene.state(gallery))") == "active"; }));
    fixture.runLua("for _ = 1, 3 do collectgarbage('step') end gallery = nil");
    fixture.runLua("scene.replace(game, {duration = 0.1})");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(left ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return shown .. ' ' .. left"), "5 0");
}

TEST_F(SceneVisitsTest, FreesWhatNothingReachesAsTheSystemRunsShortOfMemory) {
    // clang-format off
    fixture.runLua(R"(
        debug, events, graphics = require('haylen.debug'), require('haylen.events'), require('haylen.graphics')
        function alive() return debug.stats().objects.RenderTarget.alive end
        before = alive()
        picture = graphics.newRenderTarget(64, 64)
        for _ = 1, 3 do collectgarbage('step') end
        picture = nil
        events.on('appLowMemory', function() left = alive() - before end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return alive() - before"), "1");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::LowMemory});
    EXPECT_EQ(fixture.lua("return left"), "0");
}

// An app that never changes its scene, such as a feed of pictures, makes hardly any garbage of Lua, so the bytes of its pictures have to start the collector.
TEST_F(SceneVisitsTest, FreesThePicturesOfAnAppThatStaysInOneScene) {
    // clang-format off
    fixture.runLua(R"(
        debug, graphics, scene = require('haylen.debug'), require('haylen.graphics'), require('haylen.scene')
        function alive() return debug.stats().objects.RenderTarget.alive end
        before, most = alive(), 0
        scene.push({update = function()
            picture = graphics.newRenderTarget(1024, 1024)
            most = math.max(most, alive() - before)
        end})
    )");
    // clang-format on
    fixture.frames(200);
    EXPECT_LT(std::stoi(fixture.lua("return most")), 60);
}

} // namespace haylen::lua::core
