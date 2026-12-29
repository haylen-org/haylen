#include <gtest/gtest.h>
#include <lua.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "core/ScriptedScene.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/headless/Device.hpp"
#include "support/LuaFixture.hpp"
#include "support/RecordingScene.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::core {

TEST(SceneTest, ManagesTheStackWithCommandsHooksAndEvents) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        events = require('haylen.events')
        log = {}
        local function make(name)
            return {
                name = name,
                enter = function() log[#log + 1] = name .. ' enter' end,
                exit = function() log[#log + 1] = name .. ' exit' end,
                exitTransitionStarted = function() log[#log + 1] = name .. ' started' end,
                enterTransitionFinished = function() log[#log + 1] = name .. ' finished' end,
            }
        end
        root, a, b = make('root'), make('a'), make('b')
        results = {}
        events.on('sceneEnterTransitionFinished', function(event) results[#results + 1] = event.scene.name end)
        scene.push(root)
        scene.push(a)
        returned = select('#', scene.push(b, {duration = 0.4, ease = 'quadInOut', blockInput = false}))
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return scene.size() .. ' ' .. tostring(scene.transitioning()) .. ' ' .. returned"), "2 true 0");
    fixture.frames(10, 0.05);
    EXPECT_EQ(fixture.lua("return scene.size() .. ' ' .. table.concat(results, ', ')"), "3 root, a, b");
    EXPECT_EQ(fixture.lua("return scene.at(1).name .. scene.at(3).name .. tostring(scene.at(4)) .. tostring(scene.at(0)) .. #scene.list() .. scene.list()[2].name"), "rootbnilnil3a");

    fixture.runLua("log = {} scene.popToRoot()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ') .. ' | ' .. scene.size()"), "b started, b exit, a exit, root finished | 1");
    fixture.runLua("scene.push(a) scene.push(b)");
    fixture.frames(1);
    fixture.runLua("log = {} scene.popTo(2)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ') .. ' | ' .. scene.top().name"), "b started, b exit, a finished | a");

    fixture.runLua("scene.replace(b, {duration = 1}) scene.clear()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return scene.size()"), "0");
    EXPECT_NE(fixture.lua("scene.push({}, {duration = 1, onComplete = function() end})").find("Unknown option \"onComplete\"."), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({onError = function() end})").find("Unknown option \"onError\"."), std::string::npos);
    EXPECT_NE(fixture.lua("scene.push({}, {loading = 'view'})").find("The option \"loading\" of \"push\" is invalid: table expected, got string."), std::string::npos);
    EXPECT_NE(fixture.lua("scene.push({}, {fade = 1})").find("Unknown option \"fade\""), std::string::npos);
}

TEST(SceneTest, DrawsCustomTransitionsAndHearsThePause) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        graphics2d = require('haylen.graphics2d')
        log = {}
        local function note(text) return function() log[#log + 1] = text end end
        wipe = {
            switchProgress = 0.25,
            render = function(self, frame)
                local progress, outgoing, incoming = frame.progress, frame.outgoing, frame.incoming
                graphics2d.beginScreen()
                graphics2d.draw(outgoing, 0, 0, {pivotX = 0, pivotY = 0})
                graphics2d.draw(incoming, 0, 0, {pivotX = 0, pivotY = 0, width = 1920 * progress, height = 1080, source = {0, 0, incoming.width * progress, incoming.height}})
                log[#log + 1] = string.format('draw %.2f %dx%d', progress, outgoing.width, incoming.height)
            end,
        }
        game = {paused = note('game paused'), unpaused = note('game unpaused')}
        menu = {processMode = 'whenPaused', transparent = true, enter = note('menu enter'), paused = note('menu paused'), unpaused = note('menu unpaused')}
        scene.push(game)
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("scene.push(menu, {duration = 1, effect = wipe})");
    fixture.frames(4, 0.1);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "draw 0.00 1920x1080, draw 0.00 1920x1080, draw 0.10 1920x1080, draw 0.20 1920x1080");
    fixture.runLua("log = {}");
    fixture.frames(3, 0.1);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "menu enter, draw 0.30 1920x1080, draw 0.30 1920x1080, draw 0.40 1920x1080");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.runLua("log = {} haylen.setPaused(true) haylen.setPaused(false)");
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "game paused, menu unpaused, game unpaused, menu paused");
    EXPECT_NE(fixture.lua("scene.pop({duration = 1, effect = {}})").find("A transition effect needs a \"render\" method."), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({duration = 1, effect = wipe, color = '#FFFFFF'})").find("takes no color or direction"), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({duration = 1, effect = wipe, direction = 'up'})").find("takes no color or direction"), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({effect = {switchProgress = 2, render = wipe.render}})").find("between 0 and 1"), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({effect = {switchProgress = 0.5, exitProgress = 0.75, render = wipe.render}})").find("takes no \"exitProgress\""), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({effect = {switchProgress = 0, exitProgress = 2, render = wipe.render}})").find("needs an \"exitProgress\" between 0 and 1"), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({effect = 3})").find("must be the name of a built-in effect or a table"), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({duration = 1, effect = 'swirl'})").find("unknown value 'swirl'"), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({duration = 1, effect = 'wipe', direction = 'sideways'})").find("unknown value 'sideways'"), std::string::npos);
}

// A custom effect that shows both scenes exits the leaving scenes at its `exitProgress` while it still draws.
TEST(SceneTest, CustomEffectsThatShowBothScenesExitTheLeavingScenesAtTheirExitProgress) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        halfway = {switchProgress = 0, exitProgress = 0.5, render = function() end}
        scene.push({exit = function() exited = true end})
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("scene.replace({}, {duration = 1, effect = halfway})");
    fixture.frames(4, 0.2);
    EXPECT_EQ(fixture.lua("return tostring(exited) .. ' ' .. tostring(scene.transitioning())"), "nil true");
    fixture.frames(2, 0.2);
    EXPECT_EQ(fixture.lua("return tostring(exited) .. ' ' .. tostring(scene.transitioning())"), "true true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An effect that a script names takes the direction and the color of every change that asks for it by name, until its connection ends.
TEST(SceneTest, PlaysTheEffectsThatScriptsNameWithTheDirectionAndColorOfEachChange) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        made = {}
        draws = 0
        blinds = scene.addEffect('blinds', function(options)
            made[#made + 1] = options.direction .. ' ' .. options.color.r
            return {switchProgress = 0.5, render = function() draws = draws + 1 end}
        end)
        scene.push({})
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("scene.push({}, {duration = 1, effect = 'blinds', direction = 'up', color = '#FF0000'})");
    fixture.frames(3, 0.1);
    EXPECT_EQ(fixture.lua("return table.concat(made, ', ') .. ' | ' .. draws"), "up 1.0 | 3");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_NE(fixture.lua("scene.addEffect('blinds', function() end)").find("Another transition effect already has the name \"blinds\"."), std::string::npos);
    EXPECT_NE(fixture.lua("scene.addEffect('empty', function() end) scene.pop({duration = 1, effect = 'empty'})").find("The factory of a transition effect must return the table of the effect."), std::string::npos);

    fixture.runLua("blinds:disconnect()");
    EXPECT_NE(fixture.lua("scene.pop({duration = 1, effect = 'blinds'})").find("unknown value 'blinds'"), std::string::npos);
}

// An effect that a script names after a built-in one answers the short name until its connection ends, and the full name always plays the built-in one.
TEST(SceneTest, PlaysTheEffectOfAnAppBeforeTheBuiltInOneOfItsName) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        made = 0
        fade = scene.addEffect('fade', function()
            made = made + 1
            return {render = function() end}
        end)
        scene.push({})
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("scene.push({}, {duration = 0.1, effect = 'fade'})");
    fixture.frames(4, 0.1);
    EXPECT_EQ(fixture.lua("return made"), "1");

    fixture.runLua("scene.push({}, {duration = 0.1, effect = 'haylen.fade'})");
    fixture.frames(4, 0.1);
    fixture.runLua("fade:disconnect() scene.push({}, {duration = 0.1, effect = 'fade'})");
    fixture.frames(4, 0.1);
    EXPECT_EQ(fixture.lua("return made"), "1");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("scene.addEffect('haylen.fade', function() end)").find("which only the engine gives"), std::string::npos);
}

TEST(SceneTest, PlaysBuiltInEffectsWithBothScenesAlive) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        log = {}
        function make(name)
            return {
                enter = function() log[#log + 1] = name .. ' enter' end,
                exit = function() log[#log + 1] = name .. ' exit' end,
                render = function() log[#log + 1] = name .. ' render' end,
            }
        end
        menu, game = make('menu'), make('game')
        scene.push(menu)
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("log = {} done = nil require('haylen.events').on('sceneEnterTransitionFinished', function() done = true end, {once = true}) scene.replace(game, {effect = 'slideIn', direction = 'up', duration = 0.5, ease = 'quadOut'})");
    fixture.frames(1, 0.25);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "game enter, menu render, game render");
    fixture.runLua("log = {}");
    fixture.frames(3, 0.25);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ') .. ' ' .. tostring(done)"), "menu render, game render, menu render, game render, menu exit, game render true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // Every built-in effect draws both images through a frame of the transition, in every direction that applies.
    // clang-format off
    fixture.runLua(R"(
        local effects = {'fade', 'crossFade', 'moveIn', 'slideIn', 'push', 'shrinkGrow', 'flipX', 'flipY', 'zoomFlip', 'rotoZoom', 'jumpZoom', 'splitColumns', 'splitRows', 'turnOffTiles', 'fadeTiles', 'pageTurn', 'radialClockwise', 'radialCounterclockwise', 'wipe', 'inOut', 'outIn', 'iris', 'dissolve', 'pixelate'}
        local directions = {'left', 'right', 'up', 'down', 'upLeft', 'upRight', 'downLeft', 'downRight'}
        for index, name in ipairs(effects) do
            scene.replace(make(name), {effect = name, direction = directions[index % #directions + 1], color = '#203040', duration = 0.4})
        end
    )");
    // clang-format on

    for (int frame = 0; frame < 24 * 8; ++frame) {
        fixture.frames(1, 0.1);
    }

    EXPECT_EQ(fixture.lua("return scene.transitioning()"), "false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(SceneTest, LoadsScenesInCoroutinesBehindALoadingView) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/world/grass.png", std::string(image.begin(), image.end())}, {"content/world/stone.png", std::string(image.begin(), image.end())}});
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        async = require('async')
        events = require('haylen.events')
        require('haylen.assets').defineGroup('world', {'world/'})
        log = {}
        phases = {}
        mapRead, readMap = async.deferred()
        menu = {name = 'menu'}
        level = {
            load = function(self, context)
                self.context = context
                log[#log + 1] = 'load ' .. context.parameters.name
                context:progress(0.5, 'reading the map')
                mapRead:await()
                context:preloadAsync('world'):await()
                log[#log + 1] = 'loaded'
            end,
            enter = function(self, parameters) log[#log + 1] = 'enter ' .. parameters.name end,
            enterTransitionFinished = function() log[#log + 1] = 'finished' end,
        }
        view = {
            enter = function() log[#log + 1] = 'view enter' end,
            exit = function() log[#log + 1] = 'view exit' end,
            update = function(self, dt, progress) self.progress, self.message, self.lowest = progress.value, progress.message, math.min(self.lowest or 1, scene.loadingViewOpacity()) end,
            render = function(self, progress) self.rendered = progress.value end,
        }
        for _, name in ipairs({'transitionOutStarted', 'transitionOutFinished', 'transitionInFinished'}) do
            events.on(name, function(transfer) phases[#phases + 1] = name .. ' ' .. (transfer.from and transfer.from.name or 'none') .. '>' .. (transfer.to == level and 'level' or 'other') end)
        end
        scene.push(menu)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(scene.state(level)) .. ' ' .. scene.state(menu)"), "nil active");
    fixture.runLua("done = nil events.on('sceneEnterTransitionFinished', function() done = true end, {once = true}) scene.replace(level, {duration = 0.2, loading = view, parameters = {name = 'forest'}})");
    fixture.frames(4, 0.05);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ') .. ' | ' .. scene.state(level) .. ' ' .. scene.state(menu)"), "load forest, view enter | loading unloaded");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return view.progress .. ' ' .. view.message .. ' ' .. view.rendered"), "0.5 reading the map 0.5");
    EXPECT_EQ(fixture.lua("local progress = scene.loadProgress(level) return progress.value .. ' ' .. progress.message"), "0.5 reading the map");

    // The load reads its map until the test lets it go on, so a slow machine sees the same progress.
    fixture.runLua("readMap()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(done)") == "true"; }));
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "load forest, view enter, loaded, view exit, enter forest, finished");
    EXPECT_EQ(fixture.lua("return tostring(view.lowest < 1) .. ' ' .. scene.loadingViewOpacity()"), "true 0.0");
    EXPECT_EQ(fixture.lua("return table.concat(phases, ', ')"), "transitionOutStarted menu>level, transitionOutFinished menu>level, transitionInFinished none>level");
    EXPECT_EQ(fixture.lua("return scene.state(level) .. ' ' .. scene.loadProgress(level).value"), "active 1.0");
    EXPECT_NE(fixture.lua("level.context:progress(1)").find("haylen.SceneLoad\" was already released."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(SceneTest, LoadsThatPreloadNothingOrABrokenGroup) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        require('haylen.assets').defineGroup('broken', {{path = 'missing.png', type = 'texture'}})
        log = {}
        menu = {name = 'menu'}
        level = {load = function(self, context)
            log[#log + 1] = 'nothing ' .. tostring(context:preloadAsync({}):await())
            context:preloadAsync('broken')
        end}
        scene.push(menu)
    )");
    // clang-format on
    fixture.frames(1);

    // A list without groups resolves at once, and a group that fails rejects its promise and fails the load.
    fixture.runLua("require('haylen.events').on('sceneLoadFailed', function(failure) log[#log + 1] = failure.error return true end) scene.push(level)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #log") == "2"; }));
    EXPECT_EQ(fixture.lua("return log[1]"), "nothing true");
    EXPECT_TRUE(fixture.lua("return log[2]").starts_with("The asset group \"broken\" could not load: missing.png")) << fixture.lua("return log[2]");
    EXPECT_EQ(fixture.lua("return scene.top().name .. ' ' .. scene.state(level)"), "menu unloaded");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The owner or the cancellation gives up the promise of a preload of a load, while the load still holds for its groups and fails with the group that fails.
TEST(SceneTest, GivesUpThePreloadOfALoadWithItsOwnerOrItsCancellation) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene, events = require('haylen.scene'), require('haylen.events')
        require('haylen.assets').defineGroup('broken', {{path = 'missing.png', type = 'texture'}})
        log = {}
        local function record(name, promise)
            require('async').spawn(function()
                local _, message, failure = promise:await()
                log[#log + 1] = name .. ' ' .. failure.code .. ' ' .. message
            end)
        end
        level = {load = function(self, context)
            local cancellation = require('haylen').newCancellation()
            local owner = {}
            local byCancel = context:preloadAsync('broken', {cancel = cancellation})
            local byOwner = context:preloadAsync('broken', {owner = owner})
            cancellation:cancel()
            owner = nil
            collectgarbage()
            record('cancel', byCancel)
            record('owner', byOwner)
        end}
        events.on('sceneLoadFailed', function() log[#log + 1] = 'failed' return true end)
        scene.push(level)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #log") == "3"; }));
    EXPECT_EQ(fixture.lua("table.sort(log) return table.concat(log, ' | ')"), "cancel cancelled The call \"context:preloadAsync\" was cancelled. | failed | owner cancelled The call \"context:preloadAsync\" was cancelled.");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(SceneTest, ShowsScenesPushedFromCppAsFalse) {
    std::vector<std::string> log;
    test::LuaFixture fixture;
    fixture.runLua("scene = require('haylen.scene') require('haylen.events').on('sceneEntered', function(event) heard = event.scene end)");
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::RecordingScene>("native", log));
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(heard) .. ' ' .. tostring(scene.list()[1]) .. ' ' .. tostring(scene.at(1)) .. ' ' .. tostring(scene.top())"), "false false false nil");
}

TEST(SceneTest, LoadsThatReturnPromisesOrFailRouteTheChange) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        async = require('async')
        events = require('haylen.events')
        log = {}
        menu = {name = 'menu'}
        failing = {name = 'failing', load = function() async.sleep(5):await() error('the map is missing') end}
        promising = {name = 'promising', load = function() return async.promise(function() async.sleep(5):await() return true end) end}
        rejecting = {name = 'rejecting', load = function() return async.promise(function() error('rejected load', 0) end) end}
        fallback = {name = 'fallback'}
        events.on('sceneLoadFailed', function(failure) log[#log + 1] = failure.scene.name .. ' failed' end)
        scene.push(menu)
    )");
    // clang-format on
    fixture.frames(1);

    // A failed push tells its event and the log, and keeps the menu.
    fixture.runLua("scene.push(failing, {duration = 0.2})");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(#log > 0 and not scene.transitioning())") == "true"; }));
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ') .. ' | ' .. scene.top().name .. ' ' .. scene.state(failing)"), "failing failed | menu unloaded");

    // A load that returns a promise finishes with it.
    fixture.runLua("scene.push(promising)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return scene.top().name") == "promising"; }));

    // A listener that consumes the event of the failure takes it after the replaced scene left and routes to another scene, so the error screen never shows it.
    fixture.runLua("events.on('sceneLoadFailed', function(failure) routed = failure.error scene.replace(fallback) return true end, {once = true, priority = 1})");
    fixture.runLua("scene.replace(rejecting, {duration = 0.2})");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(scene.top() == fallback and not scene.transitioning())") == "true"; }));
    EXPECT_EQ(fixture.lua("return routed"), "rejected load");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(SceneTest, AFirstSceneThatFailsToLoadShowsTheErrorScreen) {
    test::LuaFixture fixture({{"source/main.lua", "require('haylen.scene').push({load = function() error('no save file') end})"}});
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("no save file"), std::string::npos);
    ASSERT_FALSE(fixture.engine().getError()->getFrames().empty());
    EXPECT_EQ(fixture.engine().getError()->getFrames().back().source, "source/main.lua");
}

TEST(SceneTest, SpawnedTasksNeverResumeOnceTheirSceneUnloaded) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        async = require('async')
        bridge = require('haylen.bridge')
        log = {}
        Level = haylen.class('Level')
        function Level:enter()
            haylen.spawn(function()
                local guard <close> = setmetatable({}, {__close = function() log[#log + 1] = 'closed' end})
                log[#log + 1] = 'waiting'
                bridge.callAsync('test.hold'):await()
                log[#log + 1] = 'resumed'
            end, {owner = self})
            haylen.spawn(function()
                async.sleep(1):await()
                log[#log + 1] = 'quick'
            end, {owner = self})
        end
        level = Level()
        scene.push(level)
    )");
    // clang-format on
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return log[#log]") == "quick"; }));
    fixture.runLua("scene.pop()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "waiting, quick, closed");

    // The call the task waited on settles after the scene is gone and resumes nothing.
    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[0].id, true, "null");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "waiting, quick, closed");

    // A task that ends its own scene stops at its next wait, where it closes.
    // clang-format off
    fixture.runLua(R"(
        log = {}
        scene.push({enter = function(self)
            haylen.spawn(function()
                local guard <close> = setmetatable({}, {__close = function() log[#log + 1] = 'closed' end})
                log[#log + 1] = 'clearing'
                scene.clear()
                async.sleep(1):await()
                log[#log + 1] = 'after clear'
            end, {owner = self})
        end})
    )");
    // clang-format on

    for (int step = 0; step < 5; ++step) {
        fixture.frames(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    EXPECT_EQ(fixture.lua("return table.concat(log, ', ') .. ' ' .. scene.size()"), "clearing, closed 0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // A task that ends its own scene and returns before any wait runs to its end.
    fixture.runLua("log = {} scene.push({enter = function(self) haylen.spawn(function() scene.clear() log[#log + 1] = 'returned' end, {owner = self}) end})");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ') .. ' ' .. scene.size()"), "returned 0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // An error in a task reaches the error screen with the stack of the task.
    fixture.runLua("haylen.spawn(function() async.sleep(1):await() error('the task broke') end, {owner = {}})");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("the task broke"), std::string::npos);
}

// The task lets go of its coroutine when it ends its own scene, and the module that the task then requires collects garbage on the main thread while the coroutine still runs.
TEST(SceneTest, ATaskThatEndsItsSceneKeepsRunningThroughACollection) {
    test::LuaFixture fixture({{"source/collector.lua", "collectgarbage() collectgarbage() return {}"}});
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        async = require('async')
        log = {}
        scene.push({enter = function(self)
            haylen.spawn(function()
                scene.clear()
                haylen.autoload('collector')
                log[#log + 1] = 'collected'
                async.sleep(1):await()
                log[#log + 1] = 'resumed'
            end, {owner = self})
        end})
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ') .. ' ' .. scene.size()"), "collected 0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(SceneTest, ATaskThatEndsItsSceneStillReportsItsErrors) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        scene.push({enter = function(self)
            haylen.spawn(function()
                scene.clear()
                error('the task broke after the clear')
            end, {owner = self})
        end})
    )");
    // clang-format on
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("the task broke after the clear"), std::string::npos);
}

TEST(SceneTest, AFailingCloseOfACancelledTaskShowsTheError) {
    {
        test::LuaFixture fixture;
        // clang-format off
        fixture.runLua(R"(
            haylen = require('haylen')
            async = require('async')
            owner = {}
            haylen.spawn(function()
                local guard <close> = setmetatable({}, {__close = function() error('the guard broke') end})
                async.sleep(1000):await()
            end, {owner = owner})
        )");
        // clang-format on
        fixture.frames(1);
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        fixture.runLua("owner = nil collectgarbage() collectgarbage()");
        fixture.frames(1);
        ASSERT_NE(fixture.engine().getError(), nullptr);
        EXPECT_NE(std::string(fixture.engine().getError()->what()).find("the guard broke"), std::string::npos);
    }

    // A table that a closing variable raises reaches the error screen as it was raised.
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        async = require('async')
        owner = {}
        haylen.spawn(function()
            local guard <close> = setmetatable({}, {__close = function()
                error(setmetatable({}, {__tostring = function() return 'The guard broke with a table.' end}))
            end})
            async.sleep(1000):await()
        end, {owner = owner})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The guard broke with a table.");
}

TEST(SceneTest, EverythingASceneOwnsEndsWhenItUnloads) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        timer = require('haylen.timer')
        tween = require('haylen.tween')
        events = require('haylen.events')
        ui = require('haylen.ui')
        changed = require('haylen.signal').newSignal()
        fired = {}
        plain = {}
        events.on('ping', function() fired[#fired + 1] = 'plain' end, {owner = plain, priority = 1})
        owner = {
            load = function(self)
                events.on('ping', function() fired[#fired + 1] = 'event' end, {owner = self})
                changed:connect(function() fired[#fired + 1] = 'signal' end, {owner = self})
            end,
            enter = function(self)
                timer.after(0.05, function() fired[#fired + 1] = 'timer' end, {owner = self})
                self.value = {x = 0}
                tween.to(self.value, 0.5, {x = 1}, {owner = self})
                self.gui = ui.mount(ui.label{text = 'hi'}, {owner = self})
            end,
            unload = function(self) fired[#fired + 1] = 'unload' end,
        }
        scene.push(owner)
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("events.emit('ping') changed:emit()");
    EXPECT_EQ(fixture.lua("return tostring(owner.gui.mounted) .. ' ' .. table.concat(fired, ', ')"), "true plain, event, signal");

    fixture.runLua("scene.pop()");
    fixture.frames(1);
    const std::string value = fixture.lua("return owner.value.x");
    fixture.runLua("events.emit('ping') changed:emit()");
    fixture.frames(10, 0.05);
    EXPECT_EQ(fixture.lua("return tostring(owner.gui.mounted) .. ' ' .. table.concat(fired, ', ')"), "false plain, event, signal, unload, plain");
    EXPECT_EQ(fixture.lua("return owner.value.x"), value);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{text = 'x'}, {owner = 3})").find("An owner must be a table or a userdata"), std::string::npos);
}

// The exit hook of a loading view and the unload hook of a scene end what their table owns even when they fail, and the failure reaches the error screen.
TEST(SceneTest, HooksThatFailToLeaveStillEndWhatTheirTableOwns) {
    {
        test::LuaFixture fixture;
        // clang-format off
        fixture.runLua(R"(
            scene = require('haylen.scene')
            timer = require('haylen.timer')
            async = require('async')
            view = {
                enter = function(self) viewTimer = timer.every(1, function() end, {owner = self}) end,
                exit = function() error('the view cannot exit') end,
            }
            scene.push({})
        )");
        // clang-format on
        fixture.frames(1);
        fixture.runLua("scene.replace({load = function() async.sleep(20):await() end}, {duration = 0.2, loading = view})");
        ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
        EXPECT_NE(std::string(fixture.engine().getError()->what()).find("the view cannot exit"), std::string::npos);
        EXPECT_EQ(fixture.lua("return viewTimer.active"), "false");
    }

    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        timer = require('haylen.timer')
        scene.push({
            enter = function(self) levelTimer = timer.every(1, function() end, {owner = self}) end,
            unload = function() error('the level cannot unload') end,
        })
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return levelTimer.active"), "true");
    fixture.runLua("scene.pop()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("the level cannot unload"), std::string::npos);
    EXPECT_EQ(fixture.lua("return levelTimer.active"), "false");
}

// The parameters of a change are values, so native code and Lua hand a Lua scene the same tables, and a value that is no data stops the change.
TEST(SceneTest, TakesTheParametersOfAChangeAsValues) {
    test::LuaFixture fixture;
    fixture.runLua("scene = require('haylen.scene') level = {enter = function(self, parameters) entered = parameters end}");
    lua_State* L = fixture.lua();
    lua_getglobal(L, "level");
    const std::shared_ptr<lua::core::ScriptedScene> level = lua::core::ScriptedScene::get(L, -1);
    lua_pop(L, 1);

    const haylen::core::Variant waves = haylen::core::Variant::fromList({haylen::core::Variant::fromInteger(3), haylen::core::Variant::fromInteger(5)});
    const haylen::core::Variant parameters = haylen::core::Variant::fromMap({{"difficulty", haylen::core::Variant::fromString("hard")}, {"waves", waves}});
    fixture.engine().getService<haylen::core::SceneManager>().push(level, {.parameters = parameters});
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return entered.difficulty .. ' ' .. entered.waves[1] .. ' ' .. entered.waves[2] .. ' ' .. #entered.waves"), "hard 3 5 2");

    EXPECT_NE(fixture.lua("scene.push({}, {parameters = {print}})").find("not a function"), std::string::npos);
}

TEST(SceneTest, PreloadsAndGivesUpPreloads) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        async = require('async')
        level = {
            load = function(self, context) self.loadedWith = context.parameters async.sleep(5):await() end,
            enter = function(self, parameters) self.enteredWith = parameters end,
        }
        local function spare(name)
            return {name = name, load = function()
                local guard <close> = setmetatable({}, {__close = function() closed[name] = true end})
                async.sleep(1000):await()
            end}
        end
        closed, givenUp = {}, {}
        function giveUp(name, preload)
            async.spawn(function()
                local _, message, failure = preload:await()
                givenUp[#givenUp + 1] = name .. ' ' .. message .. ' ' .. failure.code
            end)
        end
        byCancel, byOwner, byClear = spare('cancel'), spare('owner'), spare('clear')
        async.spawn(function() result = scene.preloadAsync(level, {parameters = 'hard'}):await() end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return scene.state(level) .. ' ' .. level.loadedWith"), "loading hard");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(result)") == "true"; }));
    EXPECT_EQ(fixture.lua("return scene.state(level)"), "loaded");
    fixture.runLua("scene.replace(level)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return scene.state(level) .. ' ' .. level.enteredWith"), "active hard");
    EXPECT_NE(fixture.lua("scene.preloadAsync(level)").find("already loaded or on the stack"), std::string::npos);

    // A cancellation, an owner that ends and a clear of the stack give a preload up and unload its scene.
    // clang-format off
    fixture.runLua(R"(
        cancellation, owner = haylen.newCancellation(), {}
        giveUp('cancel', scene.preloadAsync(byCancel, {cancel = cancellation}))
        giveUp('owner', scene.preloadAsync(byOwner, {owner = owner}))
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("cancellation:cancel() owner = nil collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #givenUp") == "2"; }));
    fixture.runLua("giveUp('clear', scene.preloadAsync(byClear))");
    fixture.frames(1);
    fixture.runLua("scene.clear()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #givenUp") == "3"; }));
    EXPECT_EQ(fixture.lua("table.sort(givenUp) return table.concat(givenUp, ' | ')"), "cancel The call \"scene.preloadAsync\" was cancelled. cancelled | clear The call \"scene.preloadAsync\" was cancelled. cancelled | owner The call \"scene.preloadAsync\" was cancelled. cancelled");
    EXPECT_EQ(fixture.lua("return scene.state(byCancel) .. ' ' .. scene.state(byOwner) .. ' ' .. scene.state(byClear) .. ' ' .. tostring(closed.cancel and closed.owner and closed.clear)"), "unloaded unloaded unloaded true");
    EXPECT_EQ(fixture.lua("return tostring(scene.state({}))"), "nil");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("scene.preloadAsync({}, {parameter = 1})").find("Unknown option \"parameter\""), std::string::npos);
    EXPECT_NE(fixture.lua("scene.push({}, {loading = 3})").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("scene.pop({parameters = 1})").find("Unknown option \"parameters\""), std::string::npos);
    EXPECT_NE(fixture.lua("scene.push({}, {loadingDelay = -1})").find("cannot be negative"), std::string::npos);
    EXPECT_NE(fixture.lua("scene.push({}, {loadingFadeOut = -0.5})").find("the loading fade-out cannot be negative"), std::string::npos);
}

TEST(SceneTest, AKeyHeldAcrossAChangePressesOnce) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        input = require('haylen.input')
        scene = require('haylen.scene')
        log = {}
        input.loadActions({actions = {{name = 'toggle', type = 'button', bindings = {'key:p'}}}})
        local menu = {update = function() if input.pressed('toggle') then log[#log + 1] = 'close' scene.pop() end end}
        scene.push({update = function() if input.pressed('toggle') then log[#log + 1] = 'open' scene.push(menu) end end})
    )");
    // clang-format on
    fixture.frames(2);

    // A tap of a few frames opens the menu, which is still held when the change ends and does not close it at once.
    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::P});
    fixture.frames(3);
    engine.handleEvent({.type = haylen::platform::Event::Type::KeyUp, .key = haylen::input::Key::P});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(log, ' ') .. ' ' .. scene.size()"), "open 2");

    engine.handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::P});
    fixture.frames(3);
    engine.handleEvent({.type = haylen::platform::Event::Type::KeyUp, .key = haylen::input::Key::P});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(log, ' ') .. ' ' .. scene.size()"), "open close 1");
}

// An app without scenes still gives owners to its timers and tweens.
TEST(SceneTest, OwnsTimersAndTweensInAnAppWithoutScenes) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.scenes"]}})"}});
    fixture.runLua("owner, target, fired = {}, {value = 0}, 0 require('haylen.timer').after(0.01, function() fired = fired + 1 end, {owner = owner}) require('haylen.tween').to(target, 0.01, {value = 1}, {owner = owner})");
    fixture.frames(5);
    EXPECT_EQ(fixture.lua("return fired .. ' ' .. tostring(target.value == 1)"), "1 true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A transition that shows both scenes draws a view for each, and the autoloads still draw once in each frame, in the view of the current scenes.
TEST(SceneTest, AutoloadsDrawOnceInEachFrameOfATransition) {
    test::LuaFixture fixture({{"source/counter.lua", "return {render = function() renders = renders + 1 end}"}});
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        renders = 0
        haylen.autoload('counter')
        scene.push({})
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("scene.push({}, {duration = 1, effect = 'crossFade'})");
    fixture.frames(2, 0.1);
    fixture.runLua("renders = 0");
    fixture.frames(3, 0.1);
    EXPECT_EQ(fixture.lua("return renders .. ' ' .. tostring(scene.transitioning())"), "3 true");
}

} // namespace haylen::lua::core
