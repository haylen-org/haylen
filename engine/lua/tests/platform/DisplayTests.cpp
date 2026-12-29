#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "platform/ProvidedDisplays.hpp"
#include "runtime/Process.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::platform {

class DisplayTest : public ::testing::Test {
  protected:
    // A primary display with a menu bar and a slower one to its right.
    [[nodiscard]] static std::vector<haylen::platform::Display> twoDisplays() {
        return {
            {.id = "main-id", .name = "main", .bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {0.0F, 25.0F, 1920.0F, 1055.0F}, .pixelDensity = 2.0F, .refreshRate = 120.0F, .headroom = 4.0F, .primary = true, .modes = {{.width = 3840, .height = 2160, .refreshRate = 120.0F, .pixelDensity = 2.0F}}},
            {.id = "side-id", .name = "side", .bounds = {1920.0F, 0.0F, 1280.0F, 1024.0F}, .workArea = {1920.0F, 0.0F, 1280.0F, 1024.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F, .modes = {{.width = 1280, .height = 1024, .refreshRate = 60.0F}, {.width = 1024, .height = 768, .refreshRate = 75.0F}}},
        };
    }

    // Opens an output of the Lua global `output` on the side display and shows it on a surface of the size.
    static void showOutput(test::LuaFixture& fixture, int width, int height) {
        openOutput(fixture);
        report(fixture, width, height);
    }

    static void openOutput(test::LuaFixture& fixture) {
        fixture.device().setDisplays(twoDisplays());
        fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
        fixture.runLua("display = require('haylen.display') events = require('haylen.events') heard = {} "
                       "for _, name in ipairs({'outputShown', 'outputHidden', 'outputResized', 'outputClosed', 'outputInput'}) do "
                       "events.on(name, function(info) heard[#heard + 1] = name .. ' ' .. (info.width or info.ending or info.type or '') .. (info.output == output and '' or ' of another output') end) end "
                       "output = display.open('side-id', {fullscreen = false, width = 800, height = 600, title = 'Board', clearColor = '#FF102030'})");
    }

    static void report(test::LuaFixture& fixture, int width, int height) {
        fixture.device().setOutputReport(1, {.surface = haylen::gpu::Surface{.size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}}, .pixelDensity = 1.0F});
        fixture.engine().handleEvent({.type = haylen::platform::Event::Type::OutputChanged, .output = 1});
    }
};

TEST_F(DisplayTest, ListsTheDisplaysWithTheirModes) {
    test::LuaFixture fixture;
    fixture.device().setDisplays(twoDisplays());
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.runLua("display = require('haylen.display') window = require('haylen.window')");
    EXPECT_EQ(fixture.lua("local all = display.list() return #all .. ' ' .. all[1].id .. ' ' .. all[1].name .. ' ' .. tostring(all[1].workArea) .. ' ' .. all[1].pixelDensity .. ' ' .. all[1].refreshRate .. ' ' .. all[1].headroom .. ' ' .. all[2].headroom .. ' ' .. tostring(all[1].primary)"), "2 main-id main Rect2D(0.0, 25.0, 1920.0, 1055.0) 2.0 120.0 4.0 1.0 true");
    EXPECT_EQ(fixture.lua("local side = display.list()[2] return tostring(side.bounds) .. ' ' .. tostring(side.primary) .. ' ' .. #side.modes .. ' ' .. side.modes[2].width .. 'x' .. side.modes[2].height .. ' ' .. side.modes[2].refreshRate .. ' ' .. side.modes[2].pixelDensity"), "Rect2D(1920.0, 0.0, 1280.0, 1024.0) false 2 1024x768 75.0 1.0");

    // The display of the window holds most of it, and a window placed by the id of a display lands there.
    EXPECT_EQ(fixture.lua("return display.current().id"), "main-id");
    fixture.device().setFrame({2200.0F, 100.0F, 640.0F, 480.0F});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowMoved});
    EXPECT_EQ(fixture.lua("return display.current().name"), "side");
    fixture.runLua("window.place({anchor = 'topLeft', display = 'main-id'})");
    EXPECT_EQ(fixture.device().getFrame(), (haylen::math::Rect2D{0.0F, 25.0F, 640.0F, 480.0F}));
}

// A browser lists only the screen of the page before the person lets it see every screen, while it tells that the device has more, and the list holds them all once the page sees them.
TEST_F(DisplayTest, TellsOfDisplaysThatTheBrowserHides) {
    test::LuaFixture fixture;
    fixture.runLua("display = require('haylen.display')");
    EXPECT_EQ(fixture.lua("return tostring(display.unlisted())"), "false");

    fixture.device().setUnlistedDisplays(true);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    EXPECT_EQ(fixture.lua("return #display.list() .. ' ' .. tostring(display.unlisted())"), "1 true");

    fixture.device().setUnlistedDisplays(false);
    fixture.device().setDisplays(twoDisplays());
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    EXPECT_EQ(fixture.lua("return #display.list() .. ' ' .. tostring(display.unlisted())"), "2 false");
}

// The list holds every display when the promise of the request resolves, and a refusal rejects with the sentence and the code of the browser.
TEST_F(DisplayTest, AsksForEveryScreen) {
    test::LuaFixture fixture;
    fixture.device().setUnlistedDisplays(true);
    fixture.device().setDisplays(twoDisplays());
    fixture.device().setEveryScreenAnswer({.state = haylen::platform::SystemAnswer::State::Denied, .message = "The person has not allowed the page to see every screen."});

    // clang-format off
    fixture.runLua(R"(
        display = require('haylen.display')
        async = require('async')
        answers = {}
        function ask()
            async.spawn(function()
                local _, message, failure = display.requestEveryScreenAsync():await()
                answers[#answers + 1] = failure and (failure.code .. ': ' .. message) or (#display.list() .. ' ' .. tostring(display.unlisted()))
            end)
        end
        ask()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "1"; }));
    EXPECT_EQ(fixture.lua("return answers[1]"), "denied: The person has not allowed the page to see every screen.");

    fixture.device().setEveryScreenAnswer({.state = haylen::platform::SystemAnswer::State::Granted});
    fixture.runLua("ask()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "2"; }));
    EXPECT_EQ(fixture.lua("return answers[2]"), "2 false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A request for every screen that its owner or its cancellation gives up rejects as cancelled, while the answer still lists every screen.
TEST_F(DisplayTest, TheOwnerOrTheCancellationGivesUpARequestForEveryScreen) {
    test::LuaFixture fixture;
    fixture.device().setUnlistedDisplays(true);
    fixture.device().setDisplays(twoDisplays());
    fixture.device().setEveryScreenAnswer({.state = haylen::platform::SystemAnswer::State::Granted});
    // clang-format off
    fixture.runLua(R"(
        display, async, haylen = require('haylen.display'), require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('owned', display.requestEveryScreenAsync({owner = owner}))
        watch('cancelled', display.requestEveryScreenAsync({cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.owned ~= nil and failures.cancelled ~= nil") == "true"; }));
    const std::string cancelled = "cancelled The call \"display.requestEveryScreenAsync\" was cancelled.";
    EXPECT_EQ(fixture.lua("return failures.owned"), cancelled);
    EXPECT_EQ(fixture.lua("return failures.cancelled"), cancelled);
    EXPECT_EQ(fixture.lua("return #display.list() .. ' ' .. tostring(display.unlisted())"), "2 false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("display.requestEveryScreenAsync({timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
}

TEST_F(DisplayTest, PublishesEveryDisplayThatConnectsDisconnectsOrChanges) {
    test::LuaFixture fixture;
    fixture.runLua("events = require('haylen.events') heard = {} "
                   "for _, name in ipairs({'displayConnected', 'displayDisconnected', 'displayChanged', 'windowDisplayChanged'}) do "
                   "events.on(name, function(info) heard[#heard + 1] = name .. ' ' .. info.display .. (info.name and (' ' .. info.name) or '') end) end");

    std::vector<haylen::platform::Display> displays = twoDisplays();
    fixture.device().setDisplays(displays);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "displayDisconnected headless headless, displayConnected main-id main, displayConnected side-id side, windowDisplayChanged main-id");

    // A display whose work area changed is published once, and a report without changes publishes nothing.
    fixture.runLua("heard = {}");
    displays[1].workArea.height = 990.0F;
    fixture.device().setDisplays(displays);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "displayChanged side-id side");

    // The window moves to the display that stays when the one that held it disconnects.
    fixture.runLua("heard = {}");
    fixture.device().setFrame({2000.0F, 0.0F, 640.0F, 480.0F});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowMoved});
    fixture.device().setDisplays({displays[0]});
    fixture.device().setFrame({0.0F, 0.0F, 640.0F, 480.0F});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "windowDisplayChanged side-id, displayDisconnected side-id side, windowDisplayChanged main-id");
    EXPECT_EQ(fixture.engine().getDisplays().getAll().size(), 1U);
    EXPECT_EQ(fixture.engine().getDisplays().find("side-id"), nullptr);
}

TEST_F(DisplayTest, GoesFullscreenOnAChosenDisplayInAChosenMode) {
    test::LuaFixture fixture;
    fixture.device().setDisplays(twoDisplays());
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.runLua("display = require('haylen.display') window = require('haylen.window')");

    // The window covers the display it goes fullscreen on, and a mode of the display makes the fullscreen exclusive, at the highest rate of its size when it names none.
    fixture.runLua("window.setFullscreenAsync(true, {display = 'side-id', mode = display.list()[2].modes[2]})");
    EXPECT_TRUE(fixture.device().isFullscreen());
    EXPECT_EQ(fixture.device().getFrame(), (haylen::math::Rect2D{1920.0F, 0.0F, 1280.0F, 1024.0F}));
    EXPECT_EQ(fixture.device().getFullscreenTarget().display, "side-id");
    ASSERT_TRUE(fixture.device().getFullscreenTarget().mode.has_value());
    EXPECT_EQ(fixture.device().getFullscreenTarget().mode->refreshRate, 75.0F);
    fixture.runLua("window.setFullscreenAsync(true, {mode = {width = 3840, height = 2160}, display = 'main-id'})");
    EXPECT_EQ(fixture.device().getFullscreenTarget().mode->refreshRate, 120.0F);
    fixture.runLua("window.setFullscreenAsync(false)");
    EXPECT_FALSE(fixture.device().isFullscreen());
    EXPECT_FALSE(fixture.device().getFullscreenTarget().mode.has_value());

    EXPECT_NE(fixture.lua("window.setFullscreenAsync(true, {display = 'gone'})").find("There is no display \"gone\" to go fullscreen on."), std::string::npos);
    EXPECT_NE(fixture.lua("window.setFullscreenAsync(true, {display = 'side-id', mode = {width = 800, height = 600, refreshRate = 60}})").find("The display \"side-id\" has no mode of 800 by 600 pixels at 60 frames per second."), std::string::npos);
    EXPECT_NE(fixture.lua("window.setFullscreenAsync(true, {mode = {width = 0, height = 600}})").find("A fullscreen mode needs a positive \"width\" and \"height\" in pixels."), std::string::npos);
    EXPECT_NE(fixture.lua("window.setFullscreenAsync(true, {screen = 1})").find("Unknown option \"screen\"."), std::string::npos);
    EXPECT_NE(fixture.lua("window.setFullscreenAsync(false, {display = 'main-id'})").find("a display or a mode only goes with true"), std::string::npos);
}

// A window that a window system moves and sizes onto its display a moment after it opened, such as a fullscreen window of Wayland, draws the color of the output meanwhile, which Wayland needs before it places the window, and the output announces itself once the window got there, with its size and scale on that display.
TEST_F(DisplayTest, AnnouncesAnOutputOnceItsWindowReachedItsPlace) {
    test::LuaFixture fixture;
    openOutput(fixture);
    fixture.device().setOutputReport(1, {.surface = haylen::gpu::Surface{.size = {.width = 2560, .height = 1440, .windowWidth = 2560, .windowHeight = 1440}}, .pixelDensity = 2.0F, .placed = false});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::OutputChanged, .output = 1});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. tostring(output.shown) .. ' ' .. table.concat(heard, ', ')"), "opening false ");
    const std::vector<haylen::gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
    EXPECT_NE(std::ranges::find_if(passes, [](const haylen::gpu::NullDevice::PassRecord& pass) { return pass.surface == 1; }), passes.end());

    fixture.device().setOutputReport(1, {.surface = haylen::gpu::Surface{.size = {.width = 1920, .height = 1080, .windowWidth = 1920, .windowHeight = 1080}}, .pixelDensity = 1.0F});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::OutputChanged, .output = 1});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. output.width .. 'x' .. output.height .. ' ' .. output.pixelDensity .. ' ' .. table.concat(heard, ', ')"), "shown 1920x1080 1.0 outputShown 1920");
}

TEST_F(DisplayTest, ShowsAnOutputOnAnotherDisplay) {
    test::LuaFixture fixture;
    showOutput(fixture, 1280, 1024);
    ASSERT_EQ(fixture.device().getOutputRequests().size(), 1U);
    const haylen::platform::headless::Device::OutputRequest& request = fixture.device().getOutputRequests().front();
    EXPECT_EQ(request.display, "side-id");
    EXPECT_FALSE(request.options.fullscreen);
    EXPECT_EQ(request.options.size, (haylen::math::Vec2{800.0F, 600.0F}));
    EXPECT_EQ(request.options.title, "Board");

    // The output draws its target into a surface of its own at the end of the frame, cleared to its color around the target.
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. output.width .. 'x' .. output.height .. ' ' .. tostring(output.target ~= nil) .. ' ' .. table.concat(heard, ', ')"), "shown 1280x1024 true outputShown 1280");
    EXPECT_EQ(fixture.device().getGpu().getAddedSurfaces().size(), 1U);
    const std::vector<haylen::gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
    const auto presented = std::ranges::find_if(passes, [](const haylen::gpu::NullDevice::PassRecord& pass) { return pass.surface == 1; });
    ASSERT_NE(presented, passes.end());
    EXPECT_TRUE(presented->swapchain);
    EXPECT_EQ(presented->draws, 1);
    EXPECT_FLOAT_EQ(presented->clear.b, 0x30 / 255.0F);

    // A surface that resizes gives the output a target of its size, and one that goes away hides the output until it comes back with the same target, which keeps its picture.
    fixture.runLua("heard = {}");
    report(fixture, 640, 512);
    const haylen::graphics::RenderTarget target = fixture.engine().getOutputs().getAll().front()->getTarget();
    fixture.device().setOutputReport(1, {});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::OutputChanged, .output = 1});
    EXPECT_TRUE(fixture.device().getGpu().getAddedSurfaces().empty());
    report(fixture, 640, 512);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.width .. ' ' .. table.concat(heard, ', ')"), "640 outputResized 640, outputHidden , outputShown 640");
    EXPECT_TRUE(fixture.engine().getOutputs().getAll().front()->getTarget() == target);

    // The pointer over the output reaches the app in its points, apart from the input of the window.
    fixture.runLua("heard = {}");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::MouseDown, .mouseButton = haylen::input::MouseButton::Right, .position = {10.0F, 20.0F}, .output = 1});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "outputInput mouseDown");

    // A person that closes the window of the output ends it, and the platform forgets it once the GPU device let go of its surface.
    fixture.runLua("heard = {}");
    fixture.device().setOutputReport(1, {.ending = haylen::platform::Output::Ending::Person});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::OutputChanged, .output = 1});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. output.ending .. ' ' .. table.concat(heard, ', ')"), "closed person outputClosed person");
    EXPECT_TRUE(fixture.device().getGpu().getAddedSurfaces().empty());
    EXPECT_EQ(fixture.device().getClosedOutputs(), (std::vector<std::uint32_t>{1}));
    EXPECT_EQ(fixture.device().getSurfacesAtClose(), (std::vector<std::size_t>{0}));
    EXPECT_TRUE(fixture.engine().getOutputs().getAll().empty());
}

// A display that a plugin provides, such as the car display of CarPlay, lists after the displays of the system with its plugin and its appearance, and an output on it shows on its surface with its work area.
TEST_F(DisplayTest, ShowsAnOutputOnADisplayOfAPlugin) {
    test::LuaFixture fixture;
    fixture.frames(1);
    haylen::platform::Display car{.id = "maps.car", .name = "Car", .bounds = {0.0F, 0.0F, 800.0F, 480.0F}, .workArea = {300.0F, 0.0F, 500.0F, 480.0F}, .pixelDensity = 2.0F};
    car.plugin = "maps";
    car.appearance = haylen::platform::Theme::Dark;
    haylen::gpu::Surface surface;
    surface.layer = &car;
    surface.size = {.width = 1600, .height = 960, .windowWidth = 1600, .windowHeight = 960};
    haylen::platform::Process::getCurrent().getProvidedDisplays().add(car, surface);
    fixture.frames(1);
    fixture.runLua("display = require('haylen.display') local listed = display.list() car = listed[#listed]");
    EXPECT_EQ(fixture.lua("return car.id .. ' ' .. car.origin .. ' ' .. car.plugin .. ' ' .. car.appearance"), "maps.car plugin maps dark");
    fixture.runLua("output = display.open('maps.car')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. output.width .. 'x' .. output.height .. ' ' .. output.workArea.x .. ' ' .. output.workArea.width .. ' ' .. output.appearance"), "shown 1600x960 300.0 500.0 dark");
    haylen::platform::Process::getCurrent().getProvidedDisplays().remove("maps.car");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. output.ending"), "closed disconnected");
}

// A car that disconnects and connects again while the phone is locked runs no frame in between, and the app hears both.
TEST_F(DisplayTest, ListsADisplayOfAPluginThatComesBackBeforeAFrame) {
    test::LuaFixture fixture;
    haylen::platform::ProvidedDisplays& provided = haylen::platform::Process::getCurrent().getProvidedDisplays();
    haylen::platform::Display car{.id = "maps.car", .name = "Car", .bounds = {0.0F, 0.0F, 800.0F, 480.0F}, .workArea = {0.0F, 0.0F, 800.0F, 480.0F}};
    car.plugin = "maps";
    haylen::gpu::Surface surface;
    surface.layer = &car;
    surface.size = {.width = 800, .height = 480, .windowWidth = 800, .windowHeight = 480};
    provided.add(car, surface);
    fixture.frames(1);
    fixture.runLua("display = require('haylen.display') heard = {} output = display.open('maps.car')");
    fixture.frames(1);
    fixture.runLua("events = require('haylen.events') for _, name in ipairs({'displayDisconnected', 'outputClosed', 'displayConnected'}) do events.on(name, function() heard[#heard + 1] = name end) end");

    provided.remove("maps.car");
    provided.add(car, surface);
    EXPECT_THROW(provided.add(car, surface), std::invalid_argument);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. table.concat(heard, ', ')"), "closed displayDisconnected, outputClosed, displayConnected");
    fixture.runLua("output = display.open('maps.car')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.state"), "shown");
    provided.remove("maps.car");
}

// A display that leaves the list ends its output whatever the platform reported, such as a monitor turned off that SDL still lists as connected.
TEST_F(DisplayTest, EndsTheOutputOfADisplayThatLeaves) {
    test::LuaFixture fixture;
    showOutput(fixture, 1280, 1024);
    fixture.frames(1);
    fixture.runLua("heard = {} events.on('displayDisconnected', function(info) heard[#heard + 1] = 'displayDisconnected ' .. info.display end)");
    fixture.device().setDisplays({twoDisplays().front()});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. output.ending .. ' ' .. table.concat(heard, ', ')"), "closed disconnected displayDisconnected side-id, outputClosed disconnected");
    EXPECT_EQ(fixture.device().getClosedOutputs(), (std::vector<std::uint32_t>{1}));
    EXPECT_EQ(fixture.device().getSurfacesAtClose(), (std::vector<std::size_t>{0}));
    EXPECT_TRUE(fixture.engine().getOutputs().getAll().empty());
}

TEST_F(DisplayTest, PresentsOutputsWithoutAllocating) {
    test::LuaFixture fixture;
    showOutput(fixture, 1280, 1024);
    fixture.frames(3);
    const test::AllocationTracker tracker;
    fixture.frames(5);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(DisplayTest, ClosesAnOutputWithItsOwner) {
    test::LuaFixture fixture;
    fixture.device().setDisplays(twoDisplays());
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.runLua("display = require('haylen.display') heard = {} require('haylen.events').on('outputClosed', function(info) heard[#heard + 1] = info.ending end) "
                   "owner = {} output = display.open('side-id', {owner = owner})");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return output.state"), "opening");

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return output.state .. ' ' .. output.ending .. ' ' .. table.concat(heard, ', ')"), "closed app app");
    EXPECT_TRUE(fixture.engine().getOutputs().getAll().empty());
}

TEST_F(DisplayTest, OpensOutputsOnlyWhereTheyCanShow) {
    test::LuaFixture fixture;
    showOutput(fixture, 1280, 1024);
    EXPECT_NE(fixture.lua("display.open('main-id')").find("The display \"main-id\" shows the window of the app, so it shows no output."), std::string::npos);
    EXPECT_NE(fixture.lua("display.open('gone')").find("There is no display \"gone\" to open an output on."), std::string::npos);
    EXPECT_NE(fixture.lua("display.open('side-id')").find("The display \"side-id\" shows another output already."), std::string::npos);
    EXPECT_NE(fixture.lua("display.open('side-id', {width = 0})").find("The window of an output needs a positive \"width\" and \"height\" in points."), std::string::npos);
    EXPECT_NE(fixture.lua("display.open('side-id', {size = 3})").find("Unknown option \"size\"."), std::string::npos);

    // The app that closes an output hears it once, and a platform that cannot show an output ends it with the reason.
    fixture.runLua("heard = {} output:close() output:close()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return output.ending .. ' ' .. table.concat(heard, ', ')"), "app outputClosed app");
    fixture.runLua("heard = {} refused = display.open('side-id')");
    fixture.device().setOutputReport(2, {.ending = haylen::platform::Output::Ending::Unsupported, .reason = "No outputs here."});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::OutputChanged, .output = 2});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return refused.state .. ' ' .. table.concat(heard, ', ')"), "closed outputClosed unsupported of another output");
}

} // namespace haylen::lua::platform
