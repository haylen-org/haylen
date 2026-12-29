#include <gtest/gtest.h>

#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "support/LuaFixture.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::lua::platform {

// An app runs another app from its folder with `haylen.embedded`, talks to it, follows its log and its errors, and keeps running when the app it runs fails or never returns.
class EmbeddedTest : public ::testing::Test {
  protected:
    // Writes the app that the test runs inside the app of the fixture, with the main script, and makes the global `runtime` of it with the options, which record the events of the app in the global `heard`.
    void runApp(const std::string& main, const std::string& options = "{}") {
        directory.write("haylen.json", R"({"name": "Test Child", "identifier": "com.haylen.app.child"})");
        directory.write("source/main.lua", main);
        fixture.runLua("embedded = require('haylen.embedded') heard = {} runtime = embedded.newRuntime([[" + directory.getPath().generic_string() + "]], " + options +
                       ") "
                       "runtime:on('message', function(name, data) heard[#heard + 1] = 'message ' .. name .. ' ' .. data.count .. ' ' .. tostring(data.hosted) end) "
                       "runtime:on('error', function(report) heard[#heard + 1] = 'error ' .. report.code .. ' ' .. report.phase end) "
                       "runtime:on('quit', function(status) heard[#heard + 1] = 'quit ' .. status end) "
                       "runtime:on('log', function(line) if line.text:find('Child is here') then heard[#heard + 1] = 'log ' .. line.level end end) "
                       "runtime:start()");
    }

    [[nodiscard]] bool heardSomething(int count = 1) {
        return fixture.frameUntil([this, count] { return fixture.lua("return #heard") == std::to_string(count); });
    }

    test::TemporaryDirectory directory;
    test::LuaFixture fixture;
};

TEST_F(EmbeddedTest, RunsAnAppWithASurfaceOfItsOwn) {
    runApp("", "{width = 320, height = 180, pixelDensity = 2, safeArea = {left = 0, top = 10, right = 0, bottom = 0}}");
    EXPECT_EQ(fixture.lua("return runtime.state .. ' ' .. runtime.width .. 'x' .. runtime.height .. ' ' .. runtime.pixelDensity .. ' ' .. runtime.safeArea.top"), "running 320.0x180.0 2.0 10.0");
    EXPECT_EQ(fixture.lua("return runtime.texture.width .. 'x' .. runtime.texture.height .. ' ' .. tostring(embedded.hosted())"), "640x360 false");

    fixture.runLua("runtime:resize(100, 50, {pixelDensity = 1})");
    EXPECT_EQ(fixture.lua("return runtime.texture.width .. 'x' .. runtime.texture.height"), "100x50");
    EXPECT_EQ(fixture.lua("return select(2, pcall(runtime.resize, runtime, 0, 50))"), "An embedded app needs a size and a pixel density that are positive numbers.");
}

TEST_F(EmbeddedTest, ExchangesMessagesWithTheApp) {
    runApp("local embedded = require('haylen.embedded') "
           "embedded.on('message', function(name, data) embedded.send('pong', {count = data.count + 1, hosted = embedded.hosted()}) end)");
    fixture.runLua("runtime:send('ping', {count = 1})");
    ASSERT_TRUE(heardSomething());
    EXPECT_EQ(fixture.lua("return heard[1]"), "message pong 2 true");
}

// The folder of an app in development holds no shaders of 3D, so it draws with those of the app around it.
TEST_F(EmbeddedTest, DrawsAViewOf3DFromTheFolderOfAnApp) {
    // clang-format off
    runApp(R"(
        local embedded = require('haylen.embedded')
        local graphics3d = require('haylen.graphics3d')
        local m = require('haylen.math')
        local world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
        world:addSprite({texture = require('haylen.graphics').newTexture(32, 32)})
        local camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
        local told = false
        require('haylen.scene').push({
            render = function() graphics3d.render(world, camera) end,
            update = function()
                if not told and graphics3d.stats().instances > 0 then
                    told = true
                    embedded.send('drawn', {count = graphics3d.stats().instances, hosted = true})
                end
            end,
        })
    )");
    // clang-format on
    ASSERT_TRUE(heardSomething());
    EXPECT_EQ(fixture.lua("return heard[1]"), "message drawn 1 true");
}

TEST_F(EmbeddedTest, HearsTheLogOfTheApp) {
    runApp("require('haylen.log').warning('Child is here.')");
    ASSERT_TRUE(heardSomething());
    EXPECT_EQ(fixture.lua("return heard[1]"), "log warning");
}

TEST_F(EmbeddedTest, StopsAnAppThatFailsAlone) {
    runApp("error('Child failed.')");
    ASSERT_TRUE(heardSomething());
    EXPECT_EQ(fixture.lua("return heard[1]"), "error runtime startup");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(EmbeddedTest, StopsAnAppThatNeverReturnsAlone) {
    runApp("local embedded = require('haylen.embedded') embedded.on('message', function() while true do end end)", "{executionBudget = 0.2}");
    fixture.runLua("runtime:send('loop', {})");
    ASSERT_TRUE(heardSomething());
    EXPECT_EQ(fixture.lua("return heard[1]"), "error executionBudget frame");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return 1 + 1"), "2");
}

// Both apps draw in every frame with what they made at their start, so a texture, a font or a target that did not come back under the handle it had breaks the contract of the device in the first frame after the loss.
TEST_F(EmbeddedTest, GoesOnWithTheStateOfBothAppsAfterTheGpuIsLost) {
    // clang-format off
    const std::string app = R"(
        local events = require('haylen.events')
        local graphics = require('haylen.graphics')
        local graphics2d = require('haylen.graphics2d')
        app = {frames = 0, kept = graphics.newTexture(4, 4, {fill = '#FFFF0000'}), painted = graphics.newTexture(4, 4, {dynamic = true}), lean = graphics.newTexture(4, 4, {keepContent = false}), target = graphics.newRenderTarget(8, 8), camera = graphics2d.newCamera()}
        function app.holds(list, value)
            for _, item in ipairs(list) do
                if item == value then return true end
            end
            return false
        end
        require('haylen.scene').push({render = function()
            app.frames = app.frames + 1
            graphics2d.beginTarget(app.target, app.camera)
            graphics2d.draw(app.kept, 4, 4)
            graphics2d.beginScreen()
            graphics2d.draw(app.target.texture, 20, 20)
            graphics2d.draw(app.painted, 40, 20)
            graphics2d.draw(app.lean, 60, 20)
            graphics2d.drawText(nil, 'Here', 80, 20)
        end})
        events.on('graphicsRestored', function(restored)
            app.lost = table.concat({tostring(app.holds(restored.textures, app.kept)), tostring(app.holds(restored.textures, app.painted)), tostring(app.holds(restored.textures, app.lean)), tostring(app.holds(restored.renderTargets, app.target))}, ' ')
            if app.report then app.report() end
        end)
    )";
    // clang-format on
    runApp(app + "function app.report() require('haylen.embedded').send(app.lost, {count = app.frames}) end");
    fixture.runLua(app);
    fixture.frames(3);
    const core::Engine* engine = &fixture.engine();
    const std::string frames = fixture.lua("return app.frames");

    dynamic_cast<gpu::NullDevice&>(fixture.engine().getGraphics().getGpu()).lose();
    ASSERT_TRUE(heardSomething());
    fixture.frames(2);
    EXPECT_EQ(&fixture.engine(), engine);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return app.lost"), "false true true true");
    EXPECT_EQ(fixture.lua("return app.frames > " + frames), "true");
    EXPECT_EQ(fixture.lua("return heard[1]:match('^message false true true true (%d+)') ~= nil and runtime.state"), "running");
}

TEST_F(EmbeddedTest, HearsTheAppQuit) {
    runApp("require('haylen').quit({status = 4})");
    ASSERT_TRUE(heardSomething());
    EXPECT_EQ(fixture.lua("return heard[1] .. ' ' .. runtime.state .. ' ' .. runtime.exitStatus"), "quit 4 stopped 4");
}

TEST_F(EmbeddedTest, EndsTheAppWithItsOwner) {
    runApp("");
    fixture.runLua("owner = {} other = embedded.newRuntime([[" + directory.getPath().generic_string() + "]], {owner = owner}) other:start()");
    EXPECT_EQ(fixture.lua("return other.state"), "running");

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(other.destroyed) .. ' ' .. tostring(other.texture)"), "true nil");
    EXPECT_EQ(fixture.lua("return select(2, pcall(other.start, other))"), "The embedded app was destroyed, so it runs no more. Make another one.");
}

// The frames of an app run by themselves, so the collector ends it only together with its owner.
TEST_F(EmbeddedTest, KeepsRunningAnAppThatNoScriptHolds) {
    runApp("local embedded = require('haylen.embedded') embedded.on('message', function(name) embedded.send(name, {count = 1}) end)");
    // clang-format off
    fixture.runLua("runtime:destroy() owner = {} function open(name, holder) "
                   "local app = embedded.newRuntime([[" + directory.getPath().generic_string() + "]], {owner = holder}) "
                   "app:on('message', function(answer) heard[#heard + 1] = answer end) app:start() app:send(name, {}) end "
                   "open('owned', owner) open('free') collectgarbage() collectgarbage()");
    // clang-format on
    ASSERT_TRUE(heardSomething(2));
    EXPECT_EQ(fixture.lua("table.sort(heard) return table.concat(heard, ' ')"), "free owned");
}

TEST_F(EmbeddedTest, ShowsTheAppInAView) {
    runApp("require('haylen.embedded').on('message', function() require('haylen.window').setTitle('Racer') end)");
    fixture.runLua("runtime:on('windowChanged', function(requests) heard[#heard + 1] = 'window ' .. requests.title .. ' ' .. requests.cursor .. ' ' .. tostring(requests.fullscreen) end) "
                   "ui = require('haylen.ui') gui = ui.mount(ui.runtimeView{id = 'app', runtime = runtime.id, width = 200, height = 100}) "
                   "runtime:send('rename', {})");
    ASSERT_TRUE(heardSomething());
    EXPECT_EQ(fixture.lua("return heard[1]"), "window Racer default false");
    EXPECT_EQ(fixture.lua("return math.type(runtime.id) .. ' ' .. tostring(runtime.id > 0) .. ' ' .. tostring(runtime.focused)"), "integer true false");
    EXPECT_EQ(fixture.lua("return select(2, pcall(runtime.on, runtime, 'resize', function() end))"), "The embedded app has no event \"resize\". Its events are \"log\", \"error\", \"stateChanged\", \"message\", \"windowChanged\" and \"quit\".");
}

// The app moves by the seconds of its frames and by its input, so a recording that plays on the app that started again takes it to the same place.
TEST_F(EmbeddedTest, PlaysARecordingOfTheAppBack) {
    runApp("local embedded = require('haylen.embedded') "
           "local input = require('haylen.input') local place, frames = 0, 0 "
           "require('haylen.stages').add('haylen.stage.update', function(dt) frames = frames + 1 place = place + dt * (input.keyDown('a') and 100 or 1) embedded.send('place', {count = string.format('%d %.6f', frames, place)}) end)",
           "{width = 64, height = 32}");
    fixture.runLua("runtime:startRecording()");
    fixture.frames(4);
    fixture.runLua("recording = runtime:stopRecording() count, recorded = #heard, heard[#heard]");
    EXPECT_EQ(fixture.lua("return recording.width .. 'x' .. recording.height .. ' ' .. recording.frames .. ' ' .. tostring(recording.duration > 0) .. ' ' .. tostring(runtime.recording)"), "64x32 4 true false");

    fixture.runLua("runtime:restart() heard = {} recording = embedded.decodeRecording(recording:encode()) "
                   "require('async').spawn(function() image = runtime:playAsync(recording, {capture = true}):await() end)");
    EXPECT_EQ(fixture.lua("return tostring(runtime.playing)"), "true");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(image ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return tostring(count > 0 and heard[count] == recorded) .. ' ' .. image.width .. 'x' .. image.height .. ' ' .. tostring(runtime.playing)"), "true 64x32 false");
    EXPECT_EQ(fixture.lua("return select(2, pcall(embedded.decodeRecording, 'nothing'))").find("The recording of an embedded app"), 0U);
}

TEST_F(EmbeddedTest, RejectsAPlaybackThatStops) {
    runApp("");
    fixture.runLua("runtime:startRecording()");
    fixture.frames(5);
    fixture.runLua("recording = runtime:stopRecording() "
                   "require('async').spawn(function() local ok, message, failure = runtime:playAsync(recording):await() code = failure.code end)");
    fixture.frames(1);
    fixture.runLua("runtime:stopPlaying()");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(code)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return code"), "cancelled");
}

TEST_F(EmbeddedTest, HandsOverTheImageOfAPlaybackWhoseAppIsDestroyedAsItQuits) {
    runApp("local frames = 0 require('haylen.stages').add('haylen.stage.update', function() frames = frames + 1 if frames == 3 then require('haylen').quit() end end)", "{width = 64, height = 32}");
    fixture.runLua("runtime:startRecording()");
    ASSERT_TRUE(heardSomething());
    fixture.runLua("recording = runtime:stopRecording() runtime:restart() runtime:on('quit', function() runtime:destroy() end) "
                   "require('async').spawn(function() image = runtime:playAsync(recording, {capture = true}):await() end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(image ~= nil and runtime.destroyed)") == "true"; }));
    EXPECT_EQ(fixture.lua("return image.width .. 'x' .. image.height"), "64x32");
}

TEST_F(EmbeddedTest, RunsALineOnTheConsoleOfTheApp) {
    runApp("require('haylen.debug').addCommand('double', function(value) return 'Twice is ' .. value * 2 .. '.' end, {parameters = {'integer'}})", "{console = true}");
    fixture.runLua("require('async').spawn(function() answer = runtime:runCommandAsync('double 21'):await() end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(answer ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return tostring(answer.ok) .. ' ' .. answer.output"), "true Twice is 42.");
}

TEST_F(EmbeddedTest, TellsWhatTheAppLeftBehind) {
    runApp("local ui = require('haylen.ui') App = {gui = ui.mount(ui.label{text = 'Here'})}");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return #runtime.leaks"), "0");
    fixture.runLua("runtime:stop()");
    EXPECT_EQ(fixture.lua("local left = runtime.leaks return #left == 0 and 'none' or left[1].name"), "none");
}

TEST_F(EmbeddedTest, RefusesWhatItCannotRun) {
    EXPECT_EQ(fixture.lua("return select(2, pcall(require('haylen.embedded').newRuntime, 'missing-folder'))"), "No app package is at \"missing-folder\". Name a folder or a zip file that holds \"haylen.json\".");
    EXPECT_EQ(fixture.lua("return select(2, pcall(require('haylen.embedded').send, 'ping', {}))"), "No other app runs this app inside it, so \"embedded.send\" has no app to send to. Check \"embedded.hosted()\" first.");
    directory.write("haylen.json", R"({"name": "Test Child", "identifier": "com.haylen.app.child"})");
    EXPECT_EQ(fixture.lua("return select(2, pcall(require('haylen.embedded').newRuntime, [[" + directory.getPath().generic_string() + "]], {executionBudget = 0}))"), "The execution budget of an embedded app must be from 0.1 to 600 seconds.");
    EXPECT_EQ(fixture.lua("return select(2, pcall(require('haylen.embedded').newRuntime, [[" + directory.getPath().generic_string() + "]], {bus = 'missing'}))"), "The mixer of the app has no bus \"missing\" for the sound of the embedded app. Name a bus that the app made, such as \"master\".");
}

} // namespace haylen::lua::platform
