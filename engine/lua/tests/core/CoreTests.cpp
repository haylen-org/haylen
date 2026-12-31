#include <gtest/gtest.h>
#include <lua.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/NativeRepliesClient.hpp"
#include "haylen/platform/ReturnHoldGestures.hpp"
#include "runtime/Owners.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::lua::core {

TEST(CoreTest, ExposesEngineInformationAndClock) {
    test::LuaFixture fixture;
    fixture.runLua("haylen = require('haylen')");

    EXPECT_EQ(fixture.lua("return haylen.platform .. ' ' .. haylen.graphicsApi"), "headless none");
    EXPECT_EQ(fixture.lua("return haylen.config.name .. ' ' .. haylen.config.design.width"), "Test App 1920.0");
    EXPECT_EQ(fixture.lua("return type(haylen.version)"), "string");

    fixture.frames(3, 0.5);
    EXPECT_EQ(fixture.lua("return haylen.frameIndex()"), "3");
    EXPECT_EQ(fixture.lua("return haylen.delta() > 0 and haylen.unscaledDelta() > 0 and haylen.elapsed() > 0"), "true");

    fixture.runLua("haylen.setTimeScale(0.5)");
    EXPECT_EQ(fixture.lua("return haylen.timeScale()"), "0.5");
    EXPECT_DOUBLE_EQ(fixture.engine().getClock().getTimeScale(), 0.5);
    fixture.runLua("haylen.setTimeScale(-2)");
    EXPECT_EQ(fixture.lua("return haylen.timeScale()"), "0.0");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(haylen.setTimeScale, math.huge) return message .. ' ' .. haylen.timeScale()"), "The time scale must be a finite number. 0.0");

    fixture.runLua("haylen.reportError('from lua')");
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "from lua");
    ASSERT_EQ(fixture.engine().getError()->getFrames().size(), 1U);
    EXPECT_EQ(fixture.engine().getError()->getFrames()[0].function, "main chunk");
    fixture.runLua("haylen.quit()");
    EXPECT_FALSE(fixture.engine().isRunning());
    EXPECT_TRUE(fixture.device().isQuitRequested());
    EXPECT_EQ(fixture.engine().getExitStatus(), 0);
}

TEST(CoreTest, QuitsWithAnExitStatus) {
    test::LuaFixture fixture;
    fixture.runLua("haylen = require('haylen')");
    EXPECT_NE(fixture.lua("haylen.quit(1)").find("bad argument #1 to 'quit' (table expected, got number)"), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.quit({code = 1})").find("Unknown option \"code\"."), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.quit({status = 1.5})").find("The option \"status\" of \"quit\" is invalid: number has no integer representation."), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.quit({status = -1})").find("The option \"status\" of \"quit\" is invalid: expected a non-negative integer."), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.quit({status = 256})").find("The option \"status\" of \"quit\" is invalid: integer out of range."), std::string::npos);
    EXPECT_TRUE(fixture.engine().isRunning());
    EXPECT_EQ(fixture.lua("return haylen.canQuit()"), "true");

    fixture.runLua("haylen.quit({status = 3})");
    EXPECT_FALSE(fixture.engine().isRunning());
    EXPECT_EQ(fixture.engine().getExitStatus(), 3);
}

TEST(CoreTest, RefusesTheEngineToAFinalizerThatRunsAsTheAppEnds) {
    test::LuaFixture fixture;
    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](haylen::core::Log::Level level, std::string_view line) {
        if (level == haylen::core::Log::Level::Warning && line.find("Lua warning:") != std::string_view::npos) {
            warnings.emplace_back(line);
        }
    });
    fixture.runLua(R"(
        local system = require('haylen.system')
        kept = setmetatable({}, {__gc = function() system.battery() end})
        require('haylen').quit({status = 3})
    )");
    // clang-format on

    haylen::platform::Player::stop();
    listener.stop();
    EXPECT_EQ(haylen::platform::Player::getExitStatus(), 3);
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_NE(warnings[0].find("The app is stopping, so its scripts reach no part of the engine anymore."), std::string::npos) << warnings[0];
}

TEST(CoreTest, LaunchesAnotherAppPackageOnceTheFrameEnds) {
    test::TemporaryDirectory guest;
    guest.write("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})");
    test::LuaFixture fixture;
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').launched())"), "false");
    EXPECT_FALSE(fixture.engine().getLaunchRequest().has_value());
    const std::string path = guest.getPath().generic_string();
    fixture.runLua("require('haylen').launch('" + path + "')");
    ASSERT_TRUE(fixture.engine().getLaunchRequest().has_value());
    EXPECT_EQ(fixture.engine().getLaunchRequest()->package, guest.getPath());
    EXPECT_EQ(fixture.engine().getLaunchRequest()->developmentServer, "");
    EXPECT_TRUE(fixture.engine().getLaunchRequest()->nativeAccess);
    EXPECT_FALSE(fixture.engine().getLaunchRequest()->address.has_value());
    fixture.runLua("require('haylen').launch('" + path + "', {address = 'https://example.com/apps/guest.zip'})");
    ASSERT_TRUE(fixture.engine().getLaunchRequest().has_value());
    EXPECT_EQ(fixture.engine().getLaunchRequest()->address, "https://example.com/apps/guest.zip");
    EXPECT_NE(fixture.lua("require('haylen').launch('" + path + "', {address = 'guest.zip'})").find("The address \"guest.zip\" of the launch holds no \"://\"."), std::string::npos);
    fixture.runLua("require('haylen').launch('" + path + "', {nativeAccess = false})");
    ASSERT_TRUE(fixture.engine().getLaunchRequest().has_value());
    EXPECT_FALSE(fixture.engine().getLaunchRequest()->nativeAccess);
    fixture.runLua("require('haylen').launch('" + path + "', {developmentServer = 'ws://192.168.0.10:8000/haylen/development?token=run'})");
    ASSERT_TRUE(fixture.engine().getLaunchRequest().has_value());
    EXPECT_EQ(fixture.engine().getLaunchRequest()->developmentServer, "ws://192.168.0.10:8000/haylen/development?token=run");
    fixture.runLua("require('haylen').launch('" + path + "', {returnOverlay = {panel = '#181D29', border = '#33394A', text = '#E2E6F1', track = '#11131C', progress = '#6A50E5'}})");
    ASSERT_TRUE(fixture.engine().getLaunchRequest().has_value());
    const platform::ReturnOverlayStyle& style = fixture.engine().getLaunchRequest()->returnOverlay;
    EXPECT_EQ(style.panel, math::Color::fromHex(0xFF181D29U));
    EXPECT_EQ(style.border, math::Color::fromHex(0xFF33394AU));
    EXPECT_EQ(style.text, math::Color::fromHex(0xFFE2E6F1U));
    EXPECT_EQ(style.track, math::Color::fromHex(0xFF11131CU));
    EXPECT_EQ(style.progress, math::Color::fromHex(0xFF6A50E5U));
    EXPECT_NE(fixture.lua("require('haylen').launch('" + path + "', {returnOverlay = {delay = 3}})").find("Unknown option \"delay\"."), std::string::npos);
    fixture.runLua("require('haylen').launch('" + path + "', {returnHold = {escape = false, back = true}})");
    ASSERT_TRUE(fixture.engine().getLaunchRequest().has_value());
    const platform::ReturnHoldGestures& gestures = fixture.engine().getLaunchRequest()->returnHold;
    EXPECT_FALSE(gestures.escape);
    EXPECT_TRUE(gestures.back);
    EXPECT_TRUE(gestures.fingers);
    EXPECT_NE(fixture.lua("require('haylen').launch('" + path + "', {returnHold = {home = true}})").find("Unknown option \"home\"."), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen').launch('" + (guest.getPath() / "missing.zip").generic_string() + "')").find("No app package is at"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen').launch('" + path + "', {developmentServer = 'http://192.168.0.10:8000/'})").find("The development server \"http://192.168.0.10:8000/\" is not an address that starts with \"ws://\" or \"wss://\"."), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen').launch('" + path + "', {server = 'ws://192.168.0.10:8000/'})").find("Unknown option \"server\"."), std::string::npos);
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}, {"source/main.lua", ""}});
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').launched())"), "true");
}

// The launch arguments reach the app as a new list each time, so a change to one list never reaches the next.
TEST(CoreTest, ReturnsTheLaunchArgumentsOfTheApp) {
    {
        test::LuaFixture plain;
        EXPECT_EQ(plain.lua("return #require('haylen').launchArguments()"), "0");
    }

    test::LuaFixture fixture({}, nullptr, {.arguments = {"--test", "PLG-011"}});
    EXPECT_EQ(fixture.lua("local arguments = require('haylen').launchArguments() arguments[3] = 'changed' return table.concat(require('haylen').launchArguments(), ' ')"), "--test PLG-011");
}

// The app reads why its engine started: for its window, or for the hold that started it without one.
TEST(CoreTest, ReturnsWhyTheEngineStarted) {
    test::LuaFixture fixture;
    EXPECT_EQ(fixture.lua("return require('haylen').launchReason()"), "window");

    haylen::core::LifetimeSource car;
    haylen::platform::Process::getCurrent().getKernel().getEngineHolds().hold("car", car.getLifetime());
    haylen::platform::Player::handleEvent({.type = haylen::platform::Event::Type::WindowDetached});
    fixture.restart();
    EXPECT_EQ(fixture.lua("return require('haylen').launchReason()"), "car");
}

// The app reads which product of it the process runs, such as the App Clip of an iOS bundle.
TEST(CoreTest, ReturnsWhichProductOfTheAppRuns) {
    {
        test::LuaFixture app;
        EXPECT_EQ(app.lua("return require('haylen').appVariant()"), "app");
    }

    test::LuaFixture clip({}, nullptr, {.appVariant = haylen::core::Engine::AppVariant::AppClip});
    EXPECT_EQ(clip.lua("return require('haylen').appVariant()"), "appClip");
}

// An engine that a background task started without a window runs `source/background.lua` without the autoloads, which hears the task and finishes it, and starts again as the app with `source/main.lua` once its window comes, which then hears the retained events that the script did not.
TEST(CoreTest, RunsTheBackgroundScriptForATaskAndTheAppOnceTheWindowComes) {
    // clang-format off
    test::LuaFixture fixture({{"source/main.lua", "script = 'main'"}, {"source/background.lua", R"(
        local haylen = require('haylen')
        script = 'background'
        require('haylen.events').on('backgroundTaskStarted', function(event)
            local task = haylen.backgroundTasks()[1]
            assert(task == event.task and task.active and task.seconds > 0)
            heard = event.name .. ' ' .. task.name .. ' ' .. #haylen.backgroundTasks()
            finished = task:finish({succeeded = false})
            again = event.task:finish()
            left = tostring(task.active) .. ' ' .. task.seconds
            refused = select(2, pcall(task.finish, task, {done = true}))
        end)
    )"}});
    // clang-format on
    EXPECT_EQ(fixture.lua("return script"), "main");

    haylen::core::LifetimeSource plugin;
    std::optional<bool> told;
    haylen::platform::Process::getCurrent().getKernel().getBackgroundTasks().start({.name = "refresh", .seconds = 30.0F, .finish = [&told](bool succeeded) { told = succeeded; }}, plugin.getLifetime());
    haylen::platform::Player::handleEvent({.type = haylen::platform::Event::Type::WindowDetached});
    fixture.restart();
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return script .. ' ' .. heard .. ' ' .. tostring(finished) .. ' ' .. tostring(again) .. ' ' .. left"), "background refresh refresh 1 true false false 0.0");
    EXPECT_NE(fixture.lua("return refused").find("Unknown option \"done\"."), std::string::npos);
    EXPECT_EQ(told, false);
    fixture.engine().getClient<haylen::platform::NativeRepliesClient>().emit({.name = "push.opened", .payload = "\"reef\"", .retain = true});
    fixture.frames(1);

    haylen::platform::Player::handleEvent({.type = haylen::platform::Event::Type::WindowAttached});
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.engine().getLaunchReason() == "window"; }));
    EXPECT_EQ(fixture.lua("return script"), "main");
    fixture.lua("require('haylen.bridge').on('push.opened', function(place) opened = (opened or '') .. place end)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return opened"), "reef") << "The app never heard the event that came while the background script ran.";
}

// An app whose start waits for its content may get its window before it starts, and the person who looks at it then sees the app and never the background script, which draws nothing. The launch screen stays until that app drew.
TEST(CoreTest, StartsAsTheAppWhenTheWindowComesBeforeTheBackgroundScript) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Refresh", "localization": {"folder": "locale"}, "content": {"delivery": [{"match": "locale/**", "mode": "onDemand"}]}})"},
        {"content/locale/en.json", R"({"menu": {"play": "Play"}})"},
        {"source/main.lua", "script = 'main'"},
        {"source/background.lua", "script = 'background'"},
    });
    // clang-format on

    haylen::core::LifetimeSource plugin;
    haylen::platform::Process::getCurrent().getKernel().getBackgroundTasks().start({.name = "refresh", .seconds = 30.0F, .finish = [](bool) {}}, plugin.getLifetime());
    haylen::platform::Player::handleEvent({.type = haylen::platform::Event::Type::WindowDetached});
    fixture.restart();
    ASSERT_EQ(fixture.engine().getLaunchReason(), "backgroundTask");
    ASSERT_TRUE(fixture.engine().getStartHolds().isHeld());

    haylen::platform::Player::handleEvent({.type = haylen::platform::Event::Type::WindowAttached});
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.engine().getLaunchReason() == "window"; }, std::chrono::seconds(10))) << "The app that the person looks at played the background script.";
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.device().isSplashScreenEnded(); }, std::chrono::seconds(10)));
    EXPECT_EQ(fixture.lua("return script"), "main");
}

// The frames of an app without a window are complete and draw nothing, so the launch screen waits for the first frame that the window shows.
TEST(CoreTest, KeepsTheLaunchScreenUntilTheWindowShowsAFrame) {
    test::LuaFixture fixture;
    haylen::core::LifetimeSource display;
    haylen::platform::Player::getKernel().getEngineHolds().hold("car", display.getLifetime());
    haylen::platform::Player::handleEvent({.type = haylen::platform::Event::Type::WindowDetached});
    fixture.restart();
    ASSERT_EQ(fixture.engine().getLaunchReason(), "car");
    fixture.frames(5);
    EXPECT_FALSE(fixture.device().isSplashScreenEnded());

    haylen::platform::Player::handleEvent({.type = haylen::platform::Event::Type::WindowAttached});
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.device().isSplashScreenEnded(); }, std::chrono::seconds(10)));
}

// A covered app draws the one frame that stays on screen under the cover, and draws again once the cover ends.
TEST(CoreTest, TellsWhetherTheFrameDraws) {
    test::LuaFixture fixture;
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').drawing())"), "true");

    fixture.device().getNativeOverlays().coverApp();
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').drawing())"), "true");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').drawing())"), "false");

    fixture.device().getNativeOverlays().uncoverApp();
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').drawing())"), "true");
}

// The first scene leaves the screen empty while it loads, and the first frame that shows it is complete.
TEST(CoreTest, TellsWhetherTheLastFrameShowedTheAppComplete) {
    // clang-format off
    test::LuaFixture fixture({{"source/main.lua", R"(
        local async, haylen, scene = require('async'), require('haylen'), require('haylen.scene')
        local Level = haylen.class('Level')
        function Level:load()
            while not opened do
                async.sleep(1):await()
            end
        end
        scene.push(Level())
    )"}});
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').frameComplete())"), "false");
    fixture.frames(5);
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').frameComplete())"), "false");

    fixture.runLua("opened = true");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.engine().isFrameComplete(); }));
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').frameComplete())"), "true");
}

// A list of downloaded apps shows each one by what its package says, read on the I/O pool.
TEST(CoreTest, ReadsWhatAnAppPackageSaysAboutItself) {
    test::TemporaryDirectory guest;
    guest.write("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest", "version": "2.1.0", "build": 7, "splash": {"logo": "brand/logo.svg"}})");
    guest.write("content/brand/logo.svg", "<svg/>");
    test::TemporaryDirectory plain;
    plain.write("haylen.json", R"({"name": "Plain", "identifier": "com.haylen.app.plain"})");
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local async = require('async')
        local haylen = require('haylen')
        async.spawn(function()
            local info = haylen.packageInfoAsync(')" + guest.getPath().generic_string() + R"('):await()
            local bare = haylen.packageInfoAsync(')" + plain.getPath().generic_string() + R"('):await()
            local _, failure = haylen.packageInfoAsync(')" + (plain.getPath() / "missing.zip").generic_string() + R"('):await()
            read = table.concat({info.name, info.identifier, info.version, info.build, info.logo, info.logoBytes, bare.name, bare.build, tostring(bare.logo), tostring(failure)}, '|')
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return read ~= nil") == "true"; }));
    const std::string read = fixture.lua("return read");
    EXPECT_EQ(read.substr(0, read.find("|nil|")), "Guest|com.haylen.app.guest|2.1.0|7|brand/logo.svg|<svg/>|Plain|1");
    EXPECT_NE(read.find("The app package could not be read. No app package is at"), std::string::npos);
}

// A read of an app package that its owner or its cancellation gives up rejects as cancelled, and its result never reaches the app.
TEST(CoreTest, TheOwnerOrTheCancellationGivesUpTheReadOfAnAppPackage) {
    test::TemporaryDirectory guest;
    guest.write("haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})");
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        async, haylen = require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('owned', haylen.packageInfoAsync(')" + guest.getPath().generic_string() + R"(', {owner = owner}))
        watch('cancelled', haylen.packageInfoAsync(')" + guest.getPath().generic_string() + R"(', {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.owned ~= nil and failures.cancelled ~= nil") == "true"; }));
    const std::string cancelled = "cancelled The call \"haylen.packageInfoAsync\" was cancelled.";
    EXPECT_EQ(fixture.lua("return failures.owned"), cancelled);
    EXPECT_EQ(fixture.lua("return failures.cancelled"), cancelled);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("haylen.packageInfoAsync('guest', {timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
}

// The app lists the plugins of its engine, without the ones that `haylen.json` removes.
TEST(CoreTest, ReadsThePluginsOfTheEngineThatTheAppRemovesAndChooses) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.video"], "choose": {"haylen.net.Net": "haylen.net"}}})"}});
    fixture.runLua("haylen = require('haylen') plugins = require('haylen.plugins')");
    EXPECT_EQ(fixture.lua("return haylen.config.engine.remove[1] .. ' ' .. #haylen.config.engine.remove"), "haylen.video 1");
    EXPECT_EQ(fixture.lua("return haylen.config.engine.choose['haylen.net.Net']"), "haylen.net");
    EXPECT_EQ(fixture.engine().findService<haylen::graphics::VideoPlugin>(), nullptr);
    EXPECT_NE(fixture.engine().findService<haylen::net::NetPlugin>(), nullptr);

    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local found = {}
        for _, plugin in ipairs(plugins.list()) do
            found[plugin.id] = plugin.scope .. ' ' .. tostring(plugin.started) .. ' ' .. type(plugin.name) .. ' ' .. type(plugin.version)
        end
        return tostring(found['haylen.video']) .. ' | ' .. found['haylen.lua'] .. ' | ' .. found['haylen.net']
    )"), "nil | engine true string string | engine true string string");
    // clang-format on
}

TEST(CoreTest, ReportsTheFixedStepClock) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "fixedRate": 30})"}});
    fixture.runLua("haylen = require('haylen')");
    EXPECT_EQ(fixture.lua("return haylen.config.fixedRate"), "30.0");
    EXPECT_EQ(fixture.lua("return haylen.fixedStep() == 1 / 30"), "true");

    fixture.frames(1, 1.0 / 60.0);
    EXPECT_EQ(fixture.lua("return haylen.interpolation()"), "0.5");
    fixture.frames(1, 1.0 / 60.0);
    EXPECT_EQ(fixture.lua("return haylen.interpolation()"), "0.0");
}

TEST(CoreTest, CountsTheFixedStepsThatTheFrameStillRuns) {
    test::LuaFixture fixture;
    fixture.runLua("haylen = require('haylen') owed = {} require('haylen.scene').push({fixedUpdate = function() owed[#owed + 1] = haylen.owedSteps() end})");
    fixture.frames(2, 0.0);
    fixture.frames(1, 3.0 / 60.0);
    EXPECT_EQ(fixture.lua("return table.concat(owed, ',')"), "2,1,0");
}

TEST(CoreTest, WritesLogsAtTheCurrentLevel) {
    test::LuaFixture fixture;
    std::vector<std::pair<haylen::core::Log::Level, std::string>> lines;
    test::LogListener listener([&lines](haylen::core::Log::Level level, std::string_view line) { lines.emplace_back(level, std::string(line)); });
    fixture.runLua("log = require('haylen.log')");
    EXPECT_EQ(fixture.lua("return log.level()"), "info");

    fixture.runLua("log.debug('hidden', 1) log.info('shown', true) log.warning('careful') log.error({})");
    haylen::core::Log::write(haylen::core::Log::Level::Debug, "hidden from C++");
    fixture.runLua("require('log').debug('hidden from Varn')");
    fixture.runLua("log.setLevel('debug') log.debug('visible')");
    EXPECT_EQ(haylen::core::Log::getLevel(), haylen::core::Log::Level::Debug);
    EXPECT_EQ(fixture.lua("return log.level()"), "debug");
    fixture.runLua("log.setLevel('error') log.warning('dropped')");
    EXPECT_EQ(fixture.lua("return log.level()"), "error");

    listener.stop();
    haylen::core::Log::setLevel(haylen::core::Log::Level::Info);
    ASSERT_EQ(lines.size(), 4U);
    EXPECT_EQ(lines[0].first, haylen::core::Log::Level::Info);
    EXPECT_NE(lines[0].second.find("shown\ttrue"), std::string::npos);
    EXPECT_EQ(lines[1].first, haylen::core::Log::Level::Warning);
    EXPECT_EQ(lines[2].first, haylen::core::Log::Level::Error);
    EXPECT_EQ(lines[3].first, haylen::core::Log::Level::Debug);
    EXPECT_NE(lines[3].second.find("visible"), std::string::npos);
    EXPECT_NE(fixture.lua("log.setLevel('loud')").find("bad argument #1 to 'setLevel' (unknown value 'loud')"), std::string::npos);
}

// The format of the platform log changes from a script while the listeners keep hearing the text of each line.
TEST(CoreTest, WritesTheLinesOfThePlatformLogInTheFormatOfTheScript) {
    test::LuaFixture fixture;
    std::vector<std::string> lines;
    test::LogListener listener([&lines](haylen::core::Log::Level, std::string_view line) { lines.emplace_back(line); });
    fixture.runLua("log = require('haylen.log')");
    EXPECT_EQ(fixture.lua("return log.format()"), "text");

    fixture.runLua("log.setFormat('jsonLines') log.info('In JSON')");
    EXPECT_EQ(haylen::core::Log::getFormat(), haylen::core::Log::Format::JsonLines);
    EXPECT_EQ(fixture.lua("return log.format()"), "jsonLines");
    fixture.runLua("log.setFormat('text')");

    listener.stop();
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_TRUE(lines[0].ends_with("] [info] In JSON")) << lines[0];
    EXPECT_NE(fixture.lua("log.setFormat('xml')").find("bad argument #1 to 'setFormat' (unknown value 'xml')"), std::string::npos);
}

// The lines of the log reach a sink in one list once in each frame, from scripts, from C++ and from other threads alike, at its level or above.
TEST(CoreTest, HandsTheLinesOfTheLogToSinksOnceInEachFrame) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        log = require('haylen.log')
        batches = {}
        sink = log.addSink(function(lines)
            local levels, messages = {}, {}
            for _, line in ipairs(lines) do
                levels[#levels + 1] = line.level
                messages[#messages + 1] = line.message
            end
            batches[#batches + 1] = {levels = table.concat(levels, ','), messages = table.concat(messages, ',')}
        end, {level = 'warning'})
    )");
    // clang-format on
    fixture.runLua("log.info('quiet') log.warning('first')");
    haylen::core::Log::write(haylen::core::Log::Level::Error, "second");
    std::thread([] { haylen::core::Log::write(haylen::core::Log::Level::Warning, "third"); }).join();
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #batches .. ' ' .. batches[1].levels"), "1 warning,error,warning");
    const std::string messages = fixture.lua("return batches[1].messages");
    EXPECT_LT(messages.find("first"), messages.find("second"));
    EXPECT_LT(messages.find("second"), messages.find("third"));
    EXPECT_EQ(messages.find("quiet"), std::string::npos);

    fixture.runLua("sink:disconnect() log.error('unheard')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #batches"), "1");
    EXPECT_NE(fixture.lua("log.addSink(function() end, {level = 'loud'})").find("unknown value 'loud'"), std::string::npos);
    EXPECT_NE(fixture.lua("log.addSink(function() end, {every = true})").find("Unknown option \"every\"."), std::string::npos);
}

TEST(CoreTest, SchedulesTimersOnTheFrameClock) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        timer = require('haylen.timer')
        fired, ticks = 0, 0
        once = timer.after(0.1, function() fired = fired + 1 end)
        repeating = timer.every(0.1, function() ticks = ticks + 1 end, {count = 3})
        resumed = 0
        paused = timer.every(0.1, function() resumed = resumed + 1 end)
        paused.paused = true
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return once.active and paused.paused"), "true");
    fixture.frames(20, 0.05);
    EXPECT_EQ(fixture.lua("return fired .. ' ' .. ticks .. ' ' .. resumed"), "1 3 0");
    EXPECT_EQ(fixture.lua("return once.active or repeating.active"), "false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.runLua("paused.paused = false");
    fixture.frames(3, 0.05);
    EXPECT_EQ(fixture.lua("return resumed > 0 and paused.active and not paused.paused"), "true");

    fixture.runLua("paused:cancel() failing = timer.after(0, function() error('timer failure') end)");
    EXPECT_EQ(fixture.lua("return paused.active"), "false");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("timer failure"), std::string::npos);
    EXPECT_NE(fixture.lua("timer.after(1, 'not a function')").find("error: "), std::string::npos);
}

// A cancelled timer never runs again and lets go of its function, and once the owner of a timer ends, nothing but the owner holds its function, even before any update follows.
TEST(CoreTest, ACancelledTimerNeverRunsAndLetsGoOfItsFunction) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        timer = require('haylen.timer')
        tracker = setmetatable({}, {__mode = 'k'})
        owner, runs, ticks = {}, 0, 0
        do
            local owned = function() runs = runs + 1 end
            local free = function() runs = runs + 1 end
            local kept = function() ticks = ticks + 1 end
            tracker[owned], tracker[free], tracker[kept] = 'owned', 'free', 'kept'
            ownedTimer = timer.every(0.1, owned, {owner = owner})
            freeTimer = timer.every(0.1, free)
            keptTimer = timer.every(0.1, kept, {owner = owner})
        end
        ownedTimer:cancel()
        freeTimer:cancel()
    )");
    // clang-format on
    fixture.frames(4, 0.1);
    EXPECT_EQ(fixture.lua("return runs .. ' ' .. tostring(ticks > 0)"), "0 true");
    EXPECT_EQ(fixture.lua("collectgarbage() collectgarbage() local left = {} for _, kind in pairs(tracker) do left[#left + 1] = kind end return table.concat(left, ' ')"), "kept");

    lua_State* L = fixture.lua();
    lua_getglobal(L, "owner");
    lua::Owners::release(L, -1);
    lua_pop(L, 1);
    EXPECT_EQ(fixture.lua("owner = nil collectgarbage() collectgarbage() return tostring(next(tracker)) .. ' ' .. tostring(keptTimer.active)"), "nil false");
}

// A wait counts on the clock of the timers, so it stops with the pause and follows the time scale, while an unscaled one counts real time, and its owner or its cancellation gives it up.
TEST(CoreTest, AWaitStopsWithThePauseAndFollowsTheTimeScale) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen, timer, async = require('haylen'), require('haylen.timer'), require('async')
        done = {}
        function wait(name, seconds, options)
            local waiting = timer.waitAsync(seconds, options)
            async.spawn(function()
                local value, message, failure = waiting:await()
                done[name] = value and 'done' or (message .. ' ' .. failure.code)
            end)
        end
        wait('paused', 0.2)
        haylen.setPaused(true)
    )");
    // clang-format on
    fixture.frames(10, 0.05);
    EXPECT_EQ(fixture.lua("return tostring(done.paused)"), "nil");
    fixture.runLua("haylen.setPaused(false)");
    fixture.frames(6, 0.05);
    EXPECT_EQ(fixture.lua("return tostring(done.paused)"), "done");

    fixture.runLua("haylen.setTimeScale(0.5) wait('scaled', 0.2) wait('unscaled', 0.2, {unscaled = true})");
    fixture.frames(6, 0.05);
    EXPECT_EQ(fixture.lua("return tostring(done.scaled) .. ' ' .. tostring(done.unscaled)"), "nil done");
    fixture.frames(6, 0.05);
    EXPECT_EQ(fixture.lua("return tostring(done.scaled)"), "done");

    // clang-format off
    fixture.runLua(R"(
        haylen.setTimeScale(1)
        owner, cancellation = {}, haylen.newCancellation()
        wait('owned', 0.2, {owner = owner})
        wait('cancelled', 0.2, {cancel = cancellation})
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    fixture.frames(10, 0.05);
    EXPECT_EQ(fixture.lua("return done.owned .. ' | ' .. done.cancelled"), "The call \"timer.waitAsync\" was cancelled. cancelled | The call \"timer.waitAsync\" was cancelled. cancelled");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("return select(2, pcall(timer.waitAsync, 1, {count = 2}))").find("Unknown option \"count\"."), std::string::npos);
}

TEST(CoreTest, ControlsTheWindow) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.lua("local w, h = window.framebufferSize() return w .. 'x' .. h"), "1920.0x1080.0");
    EXPECT_EQ(fixture.lua("return window.pixelDensity()"), "1.0");

    fixture.runLua("window.setTitle('Haylen Island') window.setFullscreenAsync(true) window.setCursor('pointingHand') window.setMouseModeAsync('locked') window.setKeyboardVisible(true)");
    EXPECT_EQ(fixture.device().getTitle(), "Haylen Island");
    EXPECT_EQ(fixture.lua("return window.fullscreen()"), "true");
    EXPECT_EQ(fixture.device().getCursor(), haylen::platform::Window::Cursor::PointingHand);
    EXPECT_EQ(fixture.lua("return window.mouseMode()"), "locked");
    EXPECT_TRUE(fixture.device().isKeyboardVisible());
    EXPECT_NE(fixture.lua("window.setCursor('spinning')").find("error: "), std::string::npos);

    EXPECT_EQ(fixture.lua("return window.resizable()"), "true");
    fixture.runLua("window.setResizable(false)");
    EXPECT_FALSE(fixture.device().isResizable());
    EXPECT_EQ(fixture.lua("return window.resizable()"), "false");
}

TEST(CoreTest, ReadsAndLocksTheOrientation) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window') events = require('haylen.events') heard = {} events.on('windowOrientationChanged', function(info) heard[#heard + 1] = info.orientation end)");
    EXPECT_EQ(fixture.lua("return window.orientation()"), "landscape");

    fixture.runLua("window.lockOrientationAsync('portrait')");
    EXPECT_EQ(fixture.device().getOrientationLock(), haylen::platform::Orientation::Portrait);
    fixture.device().resize({1080.0F, 1920.0F});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return window.orientation() .. ' ' .. table.concat(heard, ',')"), "portrait portrait");
    EXPECT_NE(fixture.lua("window.lockOrientationAsync('sideways')").find("error: "), std::string::npos);
}

TEST(CoreTest, HearsTheKeyboardAndTheNetwork) {
    test::LuaFixture fixture;
    fixture.runLua("haylen = require('haylen') events = require('haylen.events') heard = {} for _, name in ipairs({'keyboardShown', 'keyboardHidden', 'networkOffline', 'networkOnline'}) do events.on(name, function(info) heard[#heard + 1] = name .. (info and (' ' .. info.y .. ' ' .. info.height) or '') .. ' ' .. haylen.networkState() end) end");
    EXPECT_EQ(fixture.lua("return haylen.networkState()"), "unknown");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, 700.0F, 1920.0F, 380.0F}});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = false});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::KeyboardChanged});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = true});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "keyboardShown 700.0 380.0 unknown, networkOffline offline, keyboardHidden offline, networkOnline online");
}

TEST(CoreTest, RunsLuaScenesThroughTheSceneManager) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        calls = {}
        local function record(name) return function(self, value) calls[#calls + 1] = name .. (type(value) == 'table' and (':' .. value.type) or '') end end
        menu = {enter = record('menu.enter'), exit = record('menu.exit'), covered = record('menu.covered'), uncovered = record('menu.uncovered'), update = record('menu.update'), lateUpdate = record('menu.lateUpdate'), render = record('menu.render'), ui = record('menu.ui'), event = record('menu.event')}
        overlay = {transparent = true, enter = record('overlay.enter'), exit = record('overlay.exit'), fixedUpdate = record('overlay.fixed'), render = record('overlay.render')}
        scene.push(menu)
    )");
    // clang-format on

    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return scene.size() .. tostring(scene.top() == menu)"), "1true");
    fixture.runLua("calls = {} scene.push(overlay)");
    fixture.frames(1);
    haylen::platform::Event key{.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::Space};
    fixture.engine().handleEvent(key);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ',')"), "menu.covered,overlay.enter,menu.render,overlay.render,menu.ui");

    fixture.runLua("calls = {} scene.pop()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ',')"), "overlay.fixed,overlay.exit,menu.uncovered,menu.update,menu.lateUpdate,menu.render,menu.ui");

    fixture.runLua("calls = {} scene.replace(overlay, {duration = 0.2, color = '#000000'})");
    EXPECT_EQ(fixture.lua("return scene.transitioning()"), "true");
    fixture.frames(20, 0.05);
    EXPECT_EQ(fixture.lua("return scene.transitioning() or scene.top() == overlay"), "true");
    EXPECT_EQ(fixture.lua("return calls[1]"), "menu.update");

    fixture.runLua("scene.clear()");
    EXPECT_EQ(fixture.lua("return scene.size() .. tostring(scene.top())"), "0nil");
    EXPECT_NE(fixture.lua("scene.push('menu')").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("scene.push({}, {duration = 'long'})").find("error: "), std::string::npos);
}

TEST(CoreTest, ScenesMayStartOverFromTheirOwnCallbacks) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        scene = require('haylen.scene')
        calls = {}
        title = {enter = function() calls[#calls + 1] = 'title.enter' end}
        gameOver = {enter = function() calls[#calls + 1] = 'gameOver.enter' scene.clear() scene.push(title) end}
        scene.push(gameOver)
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ',')"), "gameOver.enter,title.enter");
    EXPECT_EQ(fixture.lua("return scene.size() .. tostring(scene.top() == title)"), "1true");

    // Starting over from the pause of the scene below ends the push that paused it.
    fixture.runLua("calls = {} scene.clear() scene.push({covered = function() scene.clear() scene.push(title) end})");
    fixture.frames(1);
    fixture.runLua("scene.push({enter = function() calls[#calls + 1] = 'intruder.enter' end})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ',')"), "title.enter");
    EXPECT_EQ(fixture.lua("return scene.size() .. tostring(scene.top() == title)"), "1true");

    // A change that an exit callback requests while the stack clears is dropped with the others, so a stopped app leaves no scene behind.
    fixture.runLua("calls = {} scene.clear() scene.push({exit = function() scene.push(title) end})");
    fixture.frames(1);
    fixture.runLua("scene.clear()");
    EXPECT_EQ(fixture.lua("return tostring(scene.transitioning())"), "false");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return scene.size() .. ' ' .. #calls"), "0 0");
}

TEST(CoreTest, EverySceneLeavesEvenWhenAnExitFails) {
    test::LuaFixture fixture;
    const std::string failingScenes = "scene = require('haylen.scene') for _, name in ipairs({'lower', 'upper'}) do scene.push({exit = function() error(name .. ' exit failed') end}) end";
    fixture.runLua(failingScenes);
    fixture.frames(1);
    EXPECT_NE(fixture.lua("scene.clear()").find("upper exit failed"), std::string::npos);
    EXPECT_TRUE(fixture.engine().getService<haylen::core::SceneManager>().empty());

    // Stopping the engine, which a restart or quitting does, reports the failure instead of throwing out of it.
    fixture.runLua(failingScenes);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::core::SceneManager>().size(), 2U);
    fixture.engine().stop();
    EXPECT_TRUE(fixture.engine().getService<haylen::core::SceneManager>().empty());
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("upper exit failed"), std::string::npos);
}

TEST(CoreTest, SceneMetatablesThatRaiseErrorsStopTheAppWithAMessage) {
    // Strict tables raise an error for every field they lack, which the engine meets when it looks for optional callbacks.
    {
        test::LuaFixture strict({{"source/main.lua", "require('haylen.scene').push(setmetatable({}, {__index = function(_, key) error('no field ' .. key) end}))"}});
        strict.frames(2);
        ASSERT_NE(strict.engine().getError(), nullptr);
        EXPECT_NE(std::string_view(strict.engine().getError()->what()).find("no field processMode"), std::string::npos);
    }

    test::LuaFixture opaque({{"source/main.lua", "require('haylen.scene').push(setmetatable({}, {__index = function(_, key) if key == 'transparent' then error('no field transparent') end end}))"}});
    opaque.frames(2);
    ASSERT_NE(opaque.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(opaque.engine().getError()->what()).find("no field transparent"), std::string::npos);
}

TEST(JobsTest, SplitsLongWorkAcrossFrames) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        jobs = require('haylen.jobs')
        async = require('async')
        jobs.setBudget(0.001)
        progress, other, result = 0, 0, nil
        local sum = jobs.spawn(function()
            local total = 0
            for i = 1, 300000 do
                total = total + i
                progress = i
                jobs.checkpoint()
            end
            return total
        end).promise
        jobs.spawn(function() for i = 1, 300000 do other = i jobs.checkpoint() end end)
        async.spawn(function() result = sum:await() end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return jobs.runningCount() .. ' ' .. jobs.budget()"), "2 0.001");

    // The first job uses the whole budget of the first frame, and the second one gets the next frame first.
    fixture.frames(1);
    const std::string first = fixture.lua("return progress .. ' ' .. other");
    EXPECT_NE(first.substr(0, first.find(' ')), "0");
    EXPECT_EQ(first.substr(first.find(' ') + 1), "0");
    EXPECT_NE(first.substr(0, first.find(' ')), "300000");
    fixture.frames(1);
    EXPECT_NE(fixture.lua("return other"), "0");

    // A budget that grows while the jobs run reaches their next frame.
    fixture.runLua("jobs.setBudget(0.05)");

    // The budget is time, which a loaded machine gives the jobs less of, so the jobs take as many frames as the machine needs. Each frame still moves a job on, so the jobs end within as many frames as they take steps.
    const long long steps = 600000;
    long long done = std::stoll(fixture.lua("return progress + other"));
    for (long long frame = 0; frame < steps && done < steps; ++frame) {
        fixture.frames(1);
        const long long now = std::stoll(fixture.lua("return progress + other"));
        ASSERT_GT(now, done) << "No job moved on in the frame " << frame << ".";
        done = now;
    }

    ASSERT_EQ(done, steps);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(result)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return result"), "45000150000");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(JobsTest, RejectsFailuresAndMisuse) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        jobs = require('haylen.jobs')
        async = require('async')
        outcomes = {}
        local function watch(name, promise)
            async.spawn(function()
                local value, failure = promise:await()
                outcomes[#outcomes + 1] = name .. ' ' .. tostring(value) .. ' ' .. tostring(failure)
            end)
        end
        watch('empty', jobs.spawn(function() end).promise)
        watch('broken', jobs.spawn(function() error('job exploded') end).promise)
        watch('refused', jobs.spawn(function() error(setmetatable({code = 'denied'}, {__tostring = function() return 'the job was refused' end})) end).promise)
        watch('stray', jobs.spawn(function() coroutine.yield('hi') end).promise)
        gate = {}
        watch('awaiting', jobs.spawn(function() gate.promise:await() awaited = true end).promise)
        gate.promise = jobs.spawn(function() end).promise
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return tostring(awaited)"), "nil");
    const std::string outcomes = fixture.lua("return table.concat(outcomes, ' | ')");
    EXPECT_NE(outcomes.find("empty nil nil"), std::string::npos) << outcomes;
    EXPECT_NE(outcomes.find("job exploded"), std::string::npos) << outcomes;
    EXPECT_NE(outcomes.find("global 'error'"), std::string::npos) << outcomes;
    EXPECT_NE(outcomes.find("the job was refused"), std::string::npos) << outcomes;
    EXPECT_EQ(outcomes.find('\t'), std::string::npos) << outcomes;
    EXPECT_NE(outcomes.find("may only pause at \"jobs.checkpoint\""), std::string::npos) << outcomes;
    EXPECT_EQ(fixture.lua("return jobs.runningCount()"), "0");

    EXPECT_NE(fixture.lua("jobs.checkpoint()").find("only runs inside a job"), std::string::npos);
    EXPECT_NE(fixture.lua("jobs.setBudget(0)").find("positive number"), std::string::npos);
    EXPECT_EQ(fixture.lua("jobs.setBudget(0.0000004) return jobs.budget()"), "1e-06") << "A positive budget below a microsecond gets one.";
}

TEST(JobsTest, CountsTheJobThatRuns) {
    test::LuaFixture fixture;
    fixture.runLua("jobs = require('haylen.jobs') counted = {} for index = 1, 2 do jobs.spawn(function() counted[index] = jobs.runningCount() end) end");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return counted[1] .. ' ' .. counted[2] .. ' ' .. jobs.runningCount()"), "2 1 0");
}

// A job never resumes once its owner ended, and its promise rejects without stopping the app.
TEST(JobsTest, EndsWithItsOwner) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        jobs = require('haylen.jobs')
        async = require('async')
        scene = require('haylen.scene')
        steps = 0
        level = {}
        scene.push(level)
        local work = jobs.spawn(function()
            while true do
                steps = steps + 1
                jobs.checkpoint()
            end
        end, {owner = level}).promise
        async.spawn(function()
            local _, message, failure = work:await()
            outcome = failure.code .. ' ' .. message
        end)
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_NE(fixture.lua("return steps"), "0");
    fixture.runLua("scene.pop()");
    fixture.frames(2);
    const std::string steps = fixture.lua("return steps");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return steps"), steps);
    EXPECT_EQ(fixture.lua("return outcome .. ' ' .. jobs.runningCount()"), "cancelled The job ended with its owner. 0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_EQ(fixture.lua("return select(2, pcall(jobs.spawn, function() end, {ownr = level}))"), "Unknown option \"ownr\". Did you mean \"owner\"?");
    EXPECT_NE(fixture.lua("return select(2, pcall(jobs.spawn, function() end, {owner = 4}))").find("An owner must be a table or a userdata"), std::string::npos);
}

// The task of a job ends it before its next turn, or at the checkpoint after a cancel from its own code, and its promise rejects with the code `cancelled` without stopping the app.
TEST(JobsTest, CancelsThroughItsTask) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        jobs = require('haylen.jobs')
        async = require('async')
        steps, inside = 0, 0
        waiting = jobs.spawn(function() steps = steps + 1 end)
        running = jobs.spawn(function()
            while true do
                inside = inside + 1
                if inside == 3 then running:cancel() end
                jobs.checkpoint()
            end
        end)
        outcomes = {}
        local function watch(name, task)
            async.spawn(function()
                local value, message, failure = task.promise:await()
                outcomes[#outcomes + 1] = name .. ' ' .. tostring(value) .. ' ' .. failure.code .. ' ' .. message
            end)
        end
        watch('waiting', waiting)
        watch('running', running)
        waiting:cancel()
        waiting:cancel()
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return getmetatable(waiting) .. ' ' .. tostring(waiting.active) .. ' ' .. tostring(running.active) .. ' ' .. jobs.runningCount()"), "haylen.Task false true 1");
    fixture.runLua("jobs.setBudget(math.huge)");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return #outcomes") == "2"; }));
    EXPECT_EQ(fixture.lua("return table.concat(outcomes, ' | ')"), "waiting nil cancelled The job was cancelled. | running nil cancelled The job was cancelled.");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return steps .. ' ' .. inside .. ' ' .. tostring(running.active) .. ' ' .. jobs.runningCount()"), "0 3 false 0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The to-be-closed variables of a job run however it ends: when it fails, when the app cancels it, when its owner ends and when the app stops.
TEST(JobsTest, ClosesTheVariablesOfAJobThatEndsEarly) {
    std::string closed;
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    lua_pushlightuserdata(L, &closed);
    // clang-format off
    lua_pushcclosure(L, [](lua_State* state) -> int {
        static_cast<std::string*>(lua_touserdata(state, lua_upvalueindex(1)))->append(lua_tostring(state, 1)).append(" ");
        return 0;
    }, 1);
    lua_setglobal(L, "note");
    fixture.runLua(R"(
        jobs = require('haylen.jobs')
        jobs.setBudget(0.000001)
        scene = require('haylen.scene')
        level = {}
        scene.push(level)
        local function start(name, options, last)
            return jobs.spawn(function()
                local guard <close> = setmetatable({}, {__close = function() note(name) if options then jobs.spawn(function() end) end end})
                repeat jobs.checkpoint() until last
                error('the job broke')
            end, options)
        end
        start('failed', nil, true).promise:catch(function() end)
        cancelled = start('cancelled')
        start('owned', {owner = level})
        start('stopped')
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&closed] { return closed == "failed "; }));
    fixture.frames(4);
    fixture.runLua("cancelled:cancel()");
    EXPECT_EQ(closed, "failed cancelled ");
    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(closed, "failed cancelled owned ");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    fixture.restart();
    EXPECT_EQ(closed, "failed cancelled owned stopped ");
}

TEST(SignalTest, ConnectsEmitsAndDisconnects) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local signal = require('haylen.signal')
        local changed = signal.newSignal()
        local seen = {}
        local first = changed:connect(function(name, value) seen[#seen + 1] = name .. '=' .. value end)
        changed:connect(function(name) seen[#seen + 1] = 'also ' .. name if name == 'hp' then changed:connect(function() seen[#seen + 1] = 'late' end) end end)
        changed:emit('hp', 3)
        first:disconnect()
        changed:emit('mp', 5)
        local size = changed.size
        changed:clear()
        changed:emit('gone', 0)
        return table.concat(seen, ', ') .. ' | ' .. size .. ' ' .. changed.size .. ' ' .. tostring(first.connected)
    )"), "hp=3, also hp, also mp, late | 2 0 false");
    // clang-format on
    EXPECT_NE(fixture.lua("local s = require('haylen.signal').newSignal() s:connect(function() error('listener broke') end) s:emit()").find("listener broke"), std::string::npos);

    // Lua cannot reach the metatable of a bound type, so its finalizer never runs by hand and its members never move to another value.
    EXPECT_EQ(fixture.lua("local s = require('haylen.signal').newSignal() return getmetatable(s) .. ' ' .. tostring(pcall(setmetatable, {}, getmetatable(s))) .. ' ' .. tostring(pcall(debug.setmetatable, s, nil)) .. ' ' .. s.size"), "haylen.Signal false false 0");
    EXPECT_EQ(fixture.lua("local s, values, seen = require('haylen.signal').newSignal(), {}, 0 for i = 1, 300 do values[i] = i end s:connect(function(...) seen = seen + select('#', ...) end) s:connect(function(...) seen = seen + select(300, ...) end) s:emit(table.unpack(values)) return seen"), "600");

    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local s = require('haylen.signal').newSignal()
        local calls, second = {}, nil
        s:connect(function() calls[#calls + 1] = 'first' second:disconnect() end)
        second = s:connect(function() calls[#calls + 1] = 'second' end)
        local kept = s:connect(function() calls[#calls + 1] = 'third' end)
        s:emit()
        s:clear()
        return table.concat(calls, ',') .. ' ' .. tostring(kept.connected)
    )"), "first,third false");
    // clang-format on
}

TEST(SignalTest, ConnectsWithPriorityOnceOwnersAndDeferral) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        signal = require('haylen.signal')
        hit = signal.newSignal('hit')
        calls = {}
        local function record(name) return function(...) calls[#calls + 1] = name .. ':' .. table.concat({...}, '/') end end
        hit:connect(record('normal'))
        hit:connect(record('first'), {priority = 5})
        hit:connect(record('once'), {once = true})
        later = hit:connect(record('later'), {deferred = true})
        owner = {}
        hit:connect(record('owned'), {owner = owner})
        hit:emit(1, 2)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ')"), "first:1/2 normal:1/2 once:1/2 owned:1/2");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return calls[#calls] .. ' ' .. hit.size .. ' ' .. hit.emissionCount .. ' ' .. hit.name"), "later:1/2 4 1 hit");

    fixture.runLua("calls = {} owner = nil collectgarbage() collectgarbage() later.blocked = true hit:emit(3)");
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ') .. ' ' .. tostring(later.blocked)"), "first:3 normal:3 true");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return hit.size"), "3");

    fixture.runLua("calls = {} hit.blocked = true hit:emit(4) hit.blocked = false later.blocked = false later:disconnect() hit:emit(5)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ') .. ' ' .. tostring(hit.blocked)"), "first:5 normal:5 false");
    EXPECT_EQ(fixture.lua("local list = signal.list() return #list .. ' ' .. list[1].name .. ' ' .. list[1].listeners .. ' ' .. list[1].emissions .. ' ' .. list[1].stale"), "1 hit 2 4 0");
    EXPECT_NE(fixture.lua("hit:connect(function() end, {weak = true})").find("Unknown option \"weak\""), std::string::npos);
    EXPECT_NE(fixture.lua("hit:connect(function() end, {owner = 5})").find("An owner must be a table or a userdata"), std::string::npos);

    // A deferred once listener runs its one call at the end of the frame.
    fixture.runLua("calls = {} hit:connect(function(value) calls[#calls + 1] = 'deferred once:' .. value end, {once = true, deferred = true}) hit:emit(6) hit:emit(7)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ')"), "first:6 normal:6 first:7 normal:7 deferred once:6");

    // A deferred listener that disconnects, or whose owner is collected, before the end of the frame misses the call queued for it.
    // clang-format off
    fixture.runLua(R"(
        calls = {}
        local dropped = hit:connect(function() calls[#calls + 1] = 'dropped' end, {deferred = true})
        local owner = {}
        hit:connect(function() calls[#calls + 1] = 'collected' end, {deferred = true, owner = owner})
        hit:emit(8)
        dropped:disconnect()
        owner = nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ')"), "first:8 normal:8");
}

// The values of a deferred call reach the listener on a stack that grows for them, however many the emit passed, also when a coroutine emitted them and the stack of the main thread is small.
TEST(SignalTest, DeliversADeferredCallWithManyValues) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local burst = require('haylen.signal').newSignal('burst')
        burst:connect(function(...) received = select('#', ...) .. ' ' .. select(-1, ...) end, {deferred = true})
        local values = {}
        for index = 1, 100000 do
            values[index] = index
        end
        coroutine.wrap(function() burst:emit(table.unpack(values)) end)()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return received"), "100000 100000");
}

TEST(SignalTest, DeliversADeferredCallOfASignalThatNothingElseHolds) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        do
            local spark = require('haylen.signal').newSignal('spark')
            spark:connect(function(value) received = value end, {deferred = true})
            spark:emit('lit')
        end
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return received"), "lit");
}

TEST(SignalTest, ListenersDoNotKeepTheirSignalAlive) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        signal = require('haylen.signal')
        tracker = setmetatable({}, {__mode = 'k'})
        do
            local button = {pressed = signal.newSignal()}
            tracker[button.pressed] = true
            button.pressed:connect(function() button.presses = (button.presses or 0) + 1 end)
            button.pressed:emit()
            presses = button.presses
        end
        collectgarbage() collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(next(tracker)) .. ' ' .. presses"), "nil 1");
}

TEST(CoreTest, PausesAndConfiguresTheLifecycle) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        timer = require('haylen.timer')
        counts = {game = 0, menu = 0, timer = 0, menuTimer = 0, realTimer = 0}
        game = {update = function() counts.game = counts.game + 1 end}
        menu = {processMode = 'whenPaused', transparent = true, update = function() counts.menu = counts.menu + 1 end}
        timer.every(0.1, function() counts.timer = counts.timer + 1 end)
        timer.every(0.1, function() counts.menuTimer = counts.menuTimer + 1 end, {owner = menu})
        timer.every(0.1, function() counts.realTimer = counts.realTimer + 1 end, {processMode = 'always', unscaled = true})
        scene.push(game)
        scene.push(menu)
        haylen.setTimeScale(0)
        haylen.setPaused(true)
    )");
    // clang-format on
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.game .. ' ' .. counts.menu .. ' ' .. counts.timer .. ' ' .. counts.menuTimer .. ' ' .. counts.realTimer"), "0 5 0 0 5");
    fixture.runLua("haylen.setTimeScale(1)");
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.menu .. ' ' .. counts.timer .. ' ' .. counts.menuTimer"), "10 0 5");

    EXPECT_EQ(fixture.lua("local l = haylen.lifecycle() return l.halt .. ' ' .. tostring(l.muteOnFocusLoss)"), "background false");
    fixture.runLua("haylen.setLifecycle({halt = 'inactive'})");
    EXPECT_EQ(fixture.engine().getLifecycle().halt, haylen::core::AppConfig::Lifecycle::Halt::Inactive);
    EXPECT_EQ(fixture.lua("return haylen.config.lifecycle.halt"), "background");
    EXPECT_NE(fixture.lua("haylen.setLifecycle({halt = 'sometimes'})").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.setLifecycle({pauseOnSleep = true})").find("Unknown option \"pauseOnSleep\""), std::string::npos);
    EXPECT_NE(fixture.lua("scene.push({processMode = 'sometimes'})").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("timer.after(1, function() end, {count = 2})").find("Unknown option \"count\""), std::string::npos);
}

TEST(CoreTest, TimersAndTweensFollowTheModeOfTheirOwner) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        timer = require('haylen.timer')
        tween = require('haylen.tween')
        counts = {scene = 0, table = 0}
        level = {}
        music = {processMode = 'whenPaused'}
        box = {v = 0}
        scene.push(level)
        timer.every(0.1, function() counts.scene = counts.scene + 1 end, {owner = level})
        timer.every(0.1, function() counts.table = counts.table + 1 end, {owner = music})
        tween.to(box, 100, {v = 100}, {owner = level})
        haylen.setPaused(true)
    )");
    // clang-format on
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.scene .. ' ' .. counts.table .. ' ' .. box.v"), "0 5 0");

    fixture.runLua("level.processMode = 'always' music.processMode = 'pausable'");
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.scene .. ' ' .. counts.table .. ' ' .. tostring(box.v > 0)"), "5 5 true");

    fixture.runLua("level.processMode = nil moved = box.v");
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.scene .. ' ' .. tostring(box.v == moved)"), "5 true");

    fixture.runLua("music.processMode = 'paused'");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("The \"processMode\" must be"), std::string_view::npos);
}

// An owner gives its mode once per frame to everything it owns, however much that is.
TEST(CoreTest, OwnersGiveTheirModeOncePerFrame) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        timer = require('haylen.timer')
        tween = require('haylen.tween')
        reads = 0
        owner = setmetatable({}, {__index = function(_, key) if key == 'processMode' then reads = reads + 1 end end})
        for index = 1, 20 do
            timer.every(0.01, function() end, {owner = owner})
            tween.to({x = 0}, 100, {x = 1}, {owner = owner})
        end
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("reads = 0");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return reads"), "3");
}

} // namespace haylen::lua::core
