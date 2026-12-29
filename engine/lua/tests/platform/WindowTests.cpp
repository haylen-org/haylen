#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "runtime/headless/Device.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::platform {

TEST(WindowTest, ChangesTheDesktopOptions) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.lua("return tostring(window.transparent()) .. ' ' .. tostring(window.decorated()) .. ' ' .. tostring(window.alwaysOnTop()) .. ' ' .. tostring(window.showInTaskbar()) .. ' ' .. tostring(window.focusable())"), "false true false true true");

    fixture.runLua("window.setDecorated(false) window.setAlwaysOnTop(true) window.setShowInTaskbar(false) window.setFocusable(false)");
    EXPECT_FALSE(fixture.device().isDecorated());
    EXPECT_TRUE(fixture.device().isAlwaysOnTop());
    EXPECT_FALSE(fixture.device().isShownInTaskbar());
    EXPECT_FALSE(fixture.device().isFocusable());
    EXPECT_EQ(fixture.lua("return tostring(window.decorated()) .. ' ' .. tostring(window.alwaysOnTop()) .. ' ' .. tostring(window.showInTaskbar()) .. ' ' .. tostring(window.focusable())"), "false true false false");

    EXPECT_EQ(fixture.lua("return window.canBeTransparent()"), "false");
    EXPECT_NE(fixture.lua("window.setTransparent(true)").find("window opened opaque"), std::string::npos);
    EXPECT_NE(fixture.lua("window.setDecorated(1)").find("error: "), std::string::npos);
}

// The app hears the window that goes and comes back while a hold of the engine keeps it running, and reads whether it has one.
TEST(WindowTest, TellsWhetherTheAppHasAWindow) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window') heard = {} require('haylen.events').on('windowDetached', function() heard[#heard + 1] = 'detached ' .. tostring(window.attached()) end) require('haylen.events').on('windowAttached', function() heard[#heard + 1] = 'attached ' .. tostring(window.attached()) end)");
    EXPECT_EQ(fixture.lua("return tostring(window.attached())"), "true");

    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowDetached});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowAttached});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "detached false, attached true");
}

TEST(WindowTest, ShowsTheStatusBarWithItsContentAndColor) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.lua("return window.statusBar() .. ' ' .. tostring(window.statusBarColor())"), "hidden nil");

    fixture.runLua("window.setStatusBar('dark') window.setStatusBarColor('#FFFFFF')");
    EXPECT_EQ(fixture.device().getStatusBar(), haylen::platform::Window::StatusBar::Dark);
    EXPECT_EQ(fixture.engine().getStatusBarColor(), haylen::math::Color::white());
    EXPECT_EQ(fixture.lua("return window.statusBar() .. ' ' .. window.statusBarColor().r"), "dark 1.0");

    fixture.runLua("window.setStatusBarColor(nil)");
    EXPECT_FALSE(fixture.engine().getStatusBarColor().has_value());
    EXPECT_NE(fixture.lua("window.setStatusBar('white')").find("error: "), std::string::npos);
}

// The screen stays on from the start when `haylen.json` asks for it, a script changes that later, and a restarted app starts again with the value of `haylen.json`.
TEST(WindowTest, KeepsTheScreenOnAsTheAppAsks) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"keepScreenOn": true}})"}});
    fixture.runLua("window = require('haylen.window')");
    EXPECT_TRUE(fixture.device().isScreenKeptOn());
    EXPECT_EQ(fixture.lua("return window.keepScreenOn()"), "true");

    fixture.runLua("window.setKeepScreenOnAsync(false)");
    EXPECT_FALSE(fixture.device().isScreenKeptOn());
    EXPECT_EQ(fixture.lua("return window.keepScreenOn()"), "false");
    EXPECT_NE(fixture.lua("window.setKeepScreenOnAsync('on')").find("error: "), std::string::npos);

    fixture.restart();
    EXPECT_TRUE(fixture.device().isScreenKeptOn());
}

// Fullscreen, the modes of the mouse and keeping the screen on answer on a later frame, and a refusal, such as a browser without an input of the person, rejects with its code and sentence and changes nothing.
TEST(WindowTest, AnswersFullscreenThePointerAndTheScreenOrSaysWhyNot) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        window = require('haylen.window')
        async = require('async')
        answers = {}
        function remember(promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                answers[#answers + 1] = failure and (failure.code .. ': ' .. message) or 'done'
            end)
        end
        remember(window.setFullscreenAsync(true)) remember(window.setMouseModeAsync('locked')) remember(window.setKeepScreenOnAsync(true))
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return #answers"), "0");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "3"; }));
    EXPECT_TRUE(fixture.device().isFullscreen());
    EXPECT_EQ(fixture.lua("return window.mouseMode()"), "locked");

    fixture.device().setWindowAnswer({.state = haylen::platform::SystemAnswer::State::Denied, .message = "The browser refused fullscreen."});
    fixture.runLua("remember(window.setFullscreenAsync(false)) window.setMouseModeAsync('normal')");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "4"; }));
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(answers, ' | ')"), "done | done | done | denied: The browser refused fullscreen.");
    EXPECT_TRUE(fixture.device().isFullscreen());
    EXPECT_EQ(fixture.lua("return window.mouseMode()"), "locked");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A lock of the orientation answers on a later frame, and a system that keeps the orientation of the window itself, as iPadOS does for the windows that it turns and resizes, rejects it with its code and sentence and keeps the lock that held.
TEST(WindowTest, LocksTheOrientationOrSaysWhyNot) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        window = require('haylen.window')
        async = require('async')
        answers = {}
        function remember(promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                answers[#answers + 1] = failure and (failure.code .. ': ' .. message) or 'done'
            end)
        end
        remember(window.lockOrientationAsync('portrait'))
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "1"; }));
    EXPECT_EQ(fixture.device().getOrientationLock(), haylen::platform::Orientation::Portrait);

    fixture.device().setWindowAnswer({.state = haylen::platform::SystemAnswer::State::Unsupported, .message = "The system keeps the orientation of the window."});
    fixture.runLua("remember(window.lockOrientationAsync('landscape'))");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "2"; }));
    EXPECT_EQ(fixture.lua("return table.concat(answers, ' | ')"), "done | unsupported: The system keeps the orientation of the window.");
    EXPECT_EQ(fixture.device().getOrientationLock(), haylen::platform::Orientation::Portrait);
    EXPECT_EQ(fixture.engine().getError(), nullptr) << "A refusal that the app does not await never stops it.";
}

// The newest request of another owner decides the orientation, the status bar and the cursor above the values of the app, keeps the screen on and speeds the frames, a value of the app that it holds answers why, and the values of the app come back once its owner ends.
TEST(WindowTest, CombinesTheRequestsOfOwnersWithTheValuesOfTheApp) {
    test::LuaFixture fixture;
    haylen::test::TestDevice& host = fixture.device();
    // clang-format off
    fixture.runLua(R"(
        window = require('haylen.window')
        async = require('async')
        window.lockOrientationAsync('portrait')
        window.setFrameRate(30)
        owner = {}
        window.addOrientationLock('landscape', {owner = owner})
        window.addStatusBar('dark', {owner = owner})
        window.addCursor('crosshair', {owner = owner})
        window.addKeepScreenOn({owner = owner})
        window.addFrameRate(60, {owner = owner})
        async.spawn(function()
            local _, message, failure = window.lockOrientationAsync('any'):await()
            answer = failure.code .. ': ' .. message
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return answer ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return answer"), "denied: A request of a plugin decides the orientation lock, so the window takes the lock of the app once that request ends.");
    EXPECT_EQ(host.getOrientationLock(), haylen::platform::Orientation::Landscape);
    EXPECT_EQ(host.getStatusBar(), haylen::platform::Window::StatusBar::Dark);
    EXPECT_EQ(host.getCursor(), haylen::platform::Window::Cursor::Crosshair);
    EXPECT_TRUE(host.isScreenKeptOn());
    EXPECT_EQ(host.getFrameRate(), 60);

    fixture.runLua("window.setCursor('iBeam') window.setFrameRate(nil)");
    EXPECT_EQ(host.getCursor(), haylen::platform::Window::Cursor::Crosshair);
    EXPECT_EQ(host.getFrameRate(), 0) << "An app without a rate plays every refresh, the fastest of all.";

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(host.getOrientationLock(), haylen::platform::Orientation::Any);
    EXPECT_EQ(host.getStatusBar(), haylen::platform::Window::StatusBar::Hidden);
    EXPECT_EQ(host.getCursor(), haylen::platform::Window::Cursor::IBeam);
    EXPECT_FALSE(host.isScreenKeptOn());
    EXPECT_EQ(host.getFrameRate(), 0);
}

// A mode of the mouse that the platform refuses, such as one that keeps the pointer inside a page, rejects with its code and sentence and leaves the mode as it was.
TEST(WindowTest, PutsTheMouseInEachModeOrSaysWhyNot) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        window = require('haylen.window')
        async = require('async')
        answers = {}
        function remember(promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                answers[#answers + 1] = (failure and (failure.code .. ': ' .. message) or 'done') .. ' ' .. window.mouseMode()
            end)
        end
        for _, mode in ipairs({'hidden', 'locked', 'confined', 'confinedHidden'}) do
            remember(window.setMouseModeAsync(mode))
        end
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return window.mouseMode()"), "confinedHidden");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "4"; }));

    fixture.device().setWindowAnswer({.state = haylen::platform::SystemAnswer::State::Unsupported, .message = "A browser keeps no pointer inside a page."});
    fixture.runLua("remember(window.setMouseModeAsync('confined'))");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "5"; }));
    EXPECT_EQ(fixture.lua("return table.concat(answers, ' | ')"), "done confinedHidden | done confinedHidden | done confinedHidden | done confinedHidden | unsupported: A browser keeps no pointer inside a page. confinedHidden");
    EXPECT_NE(fixture.lua("window.setMouseModeAsync('captured')").find("unknown value 'captured'"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The mode `locked` asks for the raw movement of the mouse with the option `raw`, which no other mode takes.
TEST(WindowTest, LocksTheMouseWithItsRawMovement) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window') window.setMouseModeAsync('locked', {raw = true})");
    EXPECT_EQ(fixture.lua("return window.mouseMode() .. ' ' .. tostring(window.mouseRaw())"), "locked true");

    fixture.runLua("window.setMouseModeAsync('locked')");
    EXPECT_EQ(fixture.lua("return window.mouseRaw()"), "false");
    EXPECT_NE(fixture.lua("window.setMouseModeAsync('hidden', {raw = true})").find("Only the mode \"locked\" reports the raw movement of the mouse"), std::string::npos);
    EXPECT_NE(fixture.lua("window.setMouseModeAsync('locked', {rawest = true})").find("Unknown option \"rawest\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("return window.mouseMode()"), "locked");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A call of the window that its owner or its cancellation gives up rejects as cancelled, while the request it made of the system stays.
TEST(WindowTest, TheOwnerOrTheCancellationGivesUpACallOfTheWindow) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        window, async, haylen = require('haylen.window'), require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('mouse', window.setMouseModeAsync('locked', {owner = owner}))
        watch('fullscreen', window.setFullscreenAsync(true, {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.mouse ~= nil and failures.fullscreen ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return failures.mouse"), "cancelled The call \"window.setMouseModeAsync\" was cancelled.");
    EXPECT_EQ(fixture.lua("return failures.fullscreen"), "cancelled The call \"window.setFullscreenAsync\" was cancelled.");
    EXPECT_EQ(fixture.lua("return window.mouseMode()"), "locked");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("window.setKeepScreenOnAsync(true, {timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
}

// The external displays connect as `haylen.json` asks at every start, so a restarted app keeps them, and an app that leaves the key out lets them mirror it.
TEST(WindowTest, LetsExternalDisplaysConnectAsHaylenJsonAsks) {
    {
        test::LuaFixture fixture({{"haylen.json", R"({"window": {"externalDisplays": true}})"}});
        EXPECT_TRUE(fixture.device().hasExternalDisplays());
        fixture.restart();
        EXPECT_TRUE(fixture.device().hasExternalDisplays());
    }

    test::LuaFixture mirrored;
    EXPECT_FALSE(mirrored.device().hasExternalDisplays());
    EXPECT_THROW(static_cast<void>(haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"window": {"externalDisplays": "yes"}})"))), std::invalid_argument);
}

// The GPU device makes the swapchains of the range that `haylen.json` asks for, which a script reads, and a window of standard range gives no reason where the device could make extended range.
TEST(WindowTest, ShowsTheDynamicRangeThatHaylenJsonAsksFor) {
    {
        test::LuaFixture extended({{"haylen.json", R"({"window": {"dynamicRange": "extended"}})"}});
        extended.runLua("window = require('haylen.window')");
        EXPECT_EQ(extended.lua("local range, missing = window.dynamicRange() return range .. ' ' .. tostring(missing)"), "extended nil");
    }

    test::LuaFixture standard;
    standard.runLua("window = require('haylen.window')");
    EXPECT_EQ(standard.lua("local range, missing = window.dynamicRange() return range .. ' ' .. tostring(missing)"), "standard nil");
}

// The GPU device makes the swapchains of the colors that `haylen.json` asks for, which a script reads, and a window of sRGB gives no reason where the app asked for no other colors.
TEST(WindowTest, ShowsTheColorSpaceThatHaylenJsonAsksFor) {
    {
        test::LuaFixture wide({{"haylen.json", R"({"window": {"colorSpace": "displayP3"}})"}});
        wide.runLua("window = require('haylen.window')");
        EXPECT_EQ(wide.lua("local space, missing = window.colorSpace() return space .. ' ' .. tostring(missing)"), "displayP3 nil");
    }

    test::LuaFixture standard;
    standard.runLua("window = require('haylen.window')");
    EXPECT_EQ(standard.lua("local space, missing = window.colorSpace() return space .. ' ' .. tostring(missing)"), "srgb nil");
}

// The gestures at the edges never show or hide the navigation bar, which only its own setting does.
TEST(WindowTest, HidesTheNavigationBarUnlessTheAppShowsIt) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"systemGestures": "system"}})"}});
    fixture.runLua("window = require('haylen.window')");
    EXPECT_FALSE(fixture.device().isNavigationBarVisible());
    EXPECT_EQ(fixture.lua("return window.navigationBarVisible()"), "false");
}

TEST(WindowTest, ShowsTheNavigationBarWhileTheAppAndTheRequestsAskForIt) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"navigationBar": true, "systemGestures": "deferred"}})"}});
    fixture.runLua("window = require('haylen.window')");
    EXPECT_TRUE(fixture.device().isNavigationBarVisible());
    EXPECT_EQ(fixture.lua("return window.navigationBarVisible()"), "true");

    fixture.runLua("owner = {} bar = window.addNavigationBar(false, {owner = owner})");
    EXPECT_FALSE(fixture.device().isNavigationBarVisible());
    fixture.runLua("bar:disconnect()");
    EXPECT_TRUE(fixture.device().isNavigationBarVisible());

    fixture.runLua("window.setNavigationBarVisible(false)");
    EXPECT_FALSE(fixture.device().isNavigationBarVisible());
    EXPECT_EQ(fixture.lua("return window.navigationBarVisible()"), "false");
    EXPECT_NE(fixture.lua("window.setNavigationBarVisible('hidden')").find("error: "), std::string::npos);
}

// The system gestures start as `haylen.json` asks, a script changes them later, and a restarted app starts again with the value of `haylen.json`.
TEST(WindowTest, AppliesTheSystemGesturesTheAppAsksFor) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"systemGestures": "autoHideIndicator"}})"}});
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.device().getSystemGestures(), haylen::platform::Window::SystemGestures::AutoHideIndicator);
    EXPECT_EQ(fixture.lua("return window.systemGestures()"), "autoHideIndicator");

    fixture.runLua("window.setSystemGestures('system')");
    EXPECT_EQ(fixture.device().getSystemGestures(), haylen::platform::Window::SystemGestures::System);
    EXPECT_EQ(fixture.lua("return window.systemGestures()"), "system");
    EXPECT_NE(fixture.lua("window.setSystemGestures('hidden')").find("error: "), std::string::npos);

    fixture.restart();
    EXPECT_EQ(fixture.device().getSystemGestures(), haylen::platform::Window::SystemGestures::AutoHideIndicator);
}

// The app plays at the frame rate of `haylen.json` from the start, a script lowers it for a calm screen or brings back every refresh, and a restarted app starts again with the value of `haylen.json`.
TEST(WindowTest, AimsForTheFrameRateTheAppAsks) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"frameRate": 30}})"}});
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.device().getFrameRate(), 30);
    EXPECT_EQ(fixture.lua("return window.frameRate()"), "30");

    fixture.runLua("window.setFrameRate(nil)");
    EXPECT_EQ(fixture.device().getFrameRate(), 0);
    EXPECT_NE(fixture.lua("window.setFrameRate(0)").find("The frame rate 0 is out of range. It is from 1 to 1000 frames per second. Leave it out for a frame at every refresh of the display."), std::string::npos);
    EXPECT_NE(fixture.lua("window.setFrameRate('fast')").find("error: "), std::string::npos);

    fixture.restart();
    EXPECT_EQ(fixture.device().getFrameRate(), 30);
}

// The window and the GPU device follow the wait for the refresh of the display that the app picks while it runs, and a restarted app starts again with the value of `haylen.json`.
TEST(WindowTest, WaitsForTheRefreshOfTheDisplayAsTheAppAsks) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"vsync": false}})"}});
    fixture.runLua("window = require('haylen.window')");
    EXPECT_FALSE(fixture.device().getGpu().isVsync());
    EXPECT_EQ(fixture.lua("return window.vsync()"), "false");

    fixture.runLua("window.setVsync(true)");
    EXPECT_TRUE(fixture.device().getGpu().isVsync());
    EXPECT_EQ(fixture.lua("return window.vsync()"), "true");

    fixture.restart();
    EXPECT_FALSE(fixture.device().getGpu().isVsync());
}

// A dense screen draws a framebuffer of the cap of `haylen.json`, which a script lowers or lifts, while the window keeps its size, the points of the window stay the same and the GPU device takes the smaller drawable with the size of its window. A restarted app starts again with the cap of `haylen.json`.
TEST(WindowTest, CapsThePixelDensityOfTheFramebuffer) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"maxPixelDensity": 2}})"}});
    fixture.device().setPixelDensity(3.0F);
    fixture.device().resize({2400.0F, 1080.0F});
    fixture.restart();
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.lua("local width, height = window.framebufferSize() return width .. ' ' .. height .. ' ' .. window.pixelDensity() .. ' ' .. window.maxPixelDensity()"), "1600.0 720.0 2.0 2.0");
    EXPECT_EQ(fixture.device().getGpu().getSurfaceSize(), (haylen::gpu::Surface::Size{.width = 1600, .height = 720, .windowWidth = 2400, .windowHeight = 1080}));

    fixture.runLua("window.setMaxPixelDensity(1.5)");
    EXPECT_EQ(fixture.lua("local width, height = window.framebufferSize() return width / window.pixelDensity() .. ' ' .. height / window.pixelDensity()"), "800.0 360.0");
    EXPECT_EQ(fixture.device().getGpu().getSurfaceSize(), (haylen::gpu::Surface::Size{.width = 1200, .height = 540, .windowWidth = 2400, .windowHeight = 1080}));

    // A cap at or above the density of the screen, or none, draws every pixel of the window.
    fixture.runLua("window.setMaxPixelDensity(4)");
    EXPECT_FALSE(fixture.device().getGpu().getSurfaceSize().isScaled());
    fixture.runLua("window.setMaxPixelDensity(nil)");
    EXPECT_EQ(fixture.lua("local width, height = window.framebufferSize() return width .. ' ' .. height .. ' ' .. window.pixelDensity()"), "2400.0 1080.0 3.0");
    EXPECT_NE(fixture.lua("window.setMaxPixelDensity(0)").find("The pixel density cap 0 is out of range. It is a positive number of framebuffer pixels in each point. Leave it out for every pixel of the display."), std::string::npos);
    EXPECT_NE(fixture.lua("window.setMaxPixelDensity('sharp')").find("error: "), std::string::npos);

    fixture.restart();
    EXPECT_FLOAT_EQ(fixture.device().getMaxPixelDensity(), 2.0F);
    EXPECT_EQ(fixture.device().getGpu().getSurfaceSize().width, 1600);
}

TEST(WindowTest, GivesARestartedAppTheMouseCursorAndKeyboardOfANewWindow) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window') window.setCursor('pointingHand') window.setMouseModeAsync('locked') window.setKeyboardVisible(true)");
    fixture.restart();
    EXPECT_EQ(fixture.device().getCursor(), haylen::platform::Window::Cursor::Default);
    EXPECT_EQ(fixture.engine().getWindow().getMouseMode(), haylen::platform::Window::MouseMode::Normal);
    EXPECT_FALSE(fixture.device().isKeyboardVisible());

    // The error screen frees the mouse, so its buttons stay within reach.
    fixture.runLua("window = require('haylen.window') window.setMouseModeAsync('confinedHidden')");
    fixture.engine().reportError("The app failed.");
    EXPECT_EQ(fixture.engine().getWindow().getMouseMode(), haylen::platform::Window::MouseMode::Normal);
}

TEST(WindowTest, TurnsTransparencyOffAndOn) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"transparent": true}})"}});
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.lua("return tostring(window.canBeTransparent()) .. ' ' .. tostring(window.transparent())"), "true true");
    fixture.runLua("window.setTransparent(false)");
    EXPECT_FALSE(fixture.device().isTransparent());
    EXPECT_EQ(fixture.lua("return window.transparent()"), "false");
    fixture.runLua("window.setTransparent(true)");
    EXPECT_TRUE(fixture.device().isTransparent());
}

TEST(WindowTest, MovesAndPlacesTheWindow) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.lua("return tostring(window.frame())"), "Rect2D(0.0, 0.0, 1920.0, 1080.0)");

    fixture.runLua("window.setFrame({40, 60, 800, 200}) window.setFrame(window.frame())");
    EXPECT_EQ(fixture.device().getFrame(), (haylen::math::Rect2D{40.0F, 60.0F, 800.0F, 200.0F}));
    EXPECT_NE(fixture.lua("window.setFrame({0, 0, 0, 200})").find("positive width and height expected"), std::string::npos);
    EXPECT_NE(fixture.lua("window.setFrame({0, 0, 800, -1})").find("positive width and height expected"), std::string::npos);

    // The headless desktop leaves a taskbar of 40 points at the bottom of its display.
    fixture.runLua("window.place({anchor = 'bottom', offset = {0, -8}})");
    EXPECT_EQ(fixture.device().getFrame(), (haylen::math::Rect2D{560.0F, 832.0F, 800.0F, 200.0F}));
    fixture.runLua("window.place({anchor = 'bottom', area = 'full', fill = 'width'})");
    EXPECT_EQ(fixture.device().getFrame(), (haylen::math::Rect2D{0.0F, 880.0F, 1920.0F, 200.0F}));
    fixture.runLua("window.place({x = 10, y = 20})");
    EXPECT_EQ(fixture.device().getFrame(), (haylen::math::Rect2D{10.0F, 20.0F, 1920.0F, 200.0F}));
    fixture.runLua("window.place('center')");
    EXPECT_EQ(fixture.device().getFrame(), (haylen::math::Rect2D{0.0F, 420.0F, 1920.0F, 200.0F}));
    EXPECT_NE(fixture.lua("window.place({anchor = 'middle'})").find("The key \"position.anchor\" of \"window.place\" needs \"center\", \"top\", \"bottom\", \"left\", \"right\", \"topLeft\", \"topRight\", \"bottomLeft\" or \"bottomRight\", not \"middle\"."), std::string::npos);
}

TEST(WindowTest, LetsClicksThroughOutsideTheRegions) {
    test::LuaFixture fixture;
    fixture.device().resize({960.0F, 540.0F});
    fixture.frames(1);
    fixture.runLua("window = require('haylen.window')");
    EXPECT_EQ(fixture.lua("return window.mousePassthrough()"), "off");

    fixture.runLua("window.setMousePassthrough('whole')");
    EXPECT_EQ(fixture.device().getMousePassthrough(), haylen::platform::Window::Passthrough::Whole);
    EXPECT_EQ(fixture.lua("return window.mousePassthrough()"), "whole");

    // Regions in design units follow the viewport, which shows the 1920 by 1080 design at half size here.
    fixture.runLua("window.setMousePassthrough({{x = 100, y = 200, width = 300, height = 100}, {{0, 0}, {400, 0}, {0, 400}}, require('haylen.math').rect2d(1000, 0, 20, 40)})");
    EXPECT_EQ(fixture.device().getMousePassthrough(), haylen::platform::Window::Passthrough::Regions);
    EXPECT_EQ(fixture.lua("return window.mousePassthrough()"), "regions");
    const std::vector<haylen::math::Polygon2D::Outline> expected{
        {{50.0F, 100.0F}, {200.0F, 100.0F}, {200.0F, 150.0F}, {50.0F, 150.0F}},
        {{0.0F, 0.0F}, {200.0F, 0.0F}, {0.0F, 200.0F}},
        {{500.0F, 0.0F}, {510.0F, 0.0F}, {510.0F, 20.0F}, {500.0F, 20.0F}},
    };
    EXPECT_EQ(fixture.device().getPassthroughRegions(), expected);

    fixture.runLua("window.setMousePassthrough({{8, 16, 32, 64}}, {units = 'pixels'})");
    EXPECT_EQ(fixture.device().getPassthroughRegions(), (std::vector<haylen::math::Polygon2D::Outline>{{{8.0F, 16.0F}, {40.0F, 16.0F}, {40.0F, 80.0F}, {8.0F, 80.0F}}}));
    fixture.runLua("window.setMousePassthrough({})");
    EXPECT_EQ(fixture.device().getMousePassthrough(), haylen::platform::Window::Passthrough::Regions);
    EXPECT_TRUE(fixture.device().getPassthroughRegions().empty());
    fixture.runLua("window.setMousePassthrough('off')");
    EXPECT_EQ(fixture.device().getMousePassthrough(), haylen::platform::Window::Passthrough::Off);

    EXPECT_NE(fixture.lua("window.setMousePassthrough('everywhere')").find("unknown value 'everywhere'"), std::string::npos);
    EXPECT_NE(fixture.lua("window.setMousePassthrough('regions')").find("the list of the regions expected"), std::string::npos);
    EXPECT_NE(fixture.lua("window.setMousePassthrough(true)").find("\"off\", \"whole\" or table of regions expected"), std::string::npos);
    EXPECT_NE(fixture.lua("window.setMousePassthrough({{{0, 0}, {1, 1}}})").find("at least three points"), std::string::npos);
    EXPECT_NE(fixture.lua("window.setMousePassthrough({42})").find("rectangle or a polygon"), std::string::npos);
    EXPECT_NE(fixture.lua("window.setMousePassthrough({{0, 0, 10, 10}}, {units = 'points'})").find("unknown value 'points'"), std::string::npos);
}

TEST(WindowTest, StartsDragsAndHearsTheDesktop) {
    test::LuaFixture fixture;
    fixture.runLua("window = require('haylen.window') window.startDrag() window.startDrag()");
    EXPECT_EQ(fixture.device().getDragCount(), 2);

    // Scripts hear each new position of the window and each display that connects on the event bus.
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        local events = require('haylen.events')
        events.on('windowMoved', function(moved) heard[#heard + 1] = 'windowMoved ' .. moved.x .. ' ' .. moved.y end)
        events.on('displayConnected', function(added) heard[#heard + 1] = 'displayConnected ' .. added.display end)
    )");
    // clang-format on
    fixture.frames(1);

    fixture.device().setFrame({40.0F, 60.0F, 640.0F, 480.0F});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowMoved});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowMoved});
    std::vector<haylen::platform::Display> displays = fixture.device().getDisplays();
    displays.push_back({.id = "side-id", .name = "side", .bounds = {1920.0F, 0.0F, 1280.0F, 1024.0F}, .workArea = {1920.0F, 0.0F, 1280.0F, 1024.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F});
    fixture.device().setDisplays(std::move(displays));
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::DisplaysChanged});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "windowMoved 40.0 60.0 displayConnected side-id");
}

class WindowEngineTest : public ::testing::Test {
  protected:
    // The passes of the last frame that reached the swapchain, with the alpha they cleared to and the channels their pipelines wrote.
    [[nodiscard]] static std::vector<haylen::gpu::NullDevice::PassRecord> getSwapchainPasses(test::LuaFixture& fixture) {
        std::vector<haylen::gpu::NullDevice::PassRecord> passes;
        for (const haylen::gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            if (pass.swapchain) {
                passes.push_back(pass);
            }
        }

        return passes;
    }

    [[nodiscard]] static std::vector<haylen::gpu::Device::ColorMask> getMasks(const std::vector<haylen::gpu::NullDevice::PassRecord>& passes) {
        std::vector<haylen::gpu::Device::ColorMask> masks;
        for (const haylen::gpu::NullDevice::PassRecord& pass : passes) {
            masks.insert(masks.end(), pass.masks.begin(), pass.masks.end());
        }

        return masks;
    }
};

TEST_F(WindowEngineTest, AppliesTheWindowOptionsOfHaylenJson) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"decorated": false, "alwaysOnTop": true, "showInTaskbar": false, "focusable": false, "mousePassthrough": "whole", "resizable": false}})"}});
    const haylen::test::TestDevice& host = fixture.device();
    EXPECT_FALSE(host.isDecorated());
    EXPECT_TRUE(host.isAlwaysOnTop());
    EXPECT_FALSE(host.isShownInTaskbar());
    EXPECT_FALSE(host.isFocusable());
    EXPECT_FALSE(host.isResizable());
    EXPECT_EQ(host.getMousePassthrough(), haylen::platform::Window::Passthrough::Whole);
    EXPECT_TRUE(host.getPassthroughRegions().empty());
}

TEST_F(WindowEngineTest, TakesCallsWhoseAnswerNobodyWants) {
    test::LuaFixture fixture;
    haylen::test::TestDevice& host = fixture.device();
    haylen::platform::Window& window = fixture.engine().getWindow();
    window.setMouseMode(haylen::platform::Window::MouseMode::Locked, {}, {});
    window.setKeepScreenOn(true, {});
    window.enterFullscreen({}, {});
    EXPECT_EQ(window.getMouseMode(), haylen::platform::Window::MouseMode::Locked);
    EXPECT_TRUE(host.isScreenKeptOn());
    EXPECT_TRUE(host.isFullscreen());

    window.setFullscreen(false, {});
    EXPECT_FALSE(host.isFullscreen());
}

// A fullscreen on a display that is gone leaves nothing behind, so the window leaves the fullscreen of a plugin once its request ends.
TEST_F(WindowEngineTest, KeepsNoFullscreenThatItRefused) {
    test::LuaFixture fixture;
    haylen::platform::Window& window = fixture.engine().getWindow();
    haylen::core::Connection video = window.addFullscreen(true, {}, {});
    EXPECT_TRUE(fixture.device().isFullscreen());
    EXPECT_THROW(window.enterFullscreen({.display = "gone", .mode = {}}, {}), std::invalid_argument);

    video.disconnect();
    EXPECT_FALSE(fixture.device().isFullscreen());
}

// The engine paints the color behind the status bar on a canvas of its own, only while the status bar shows over the visible area.
TEST_F(WindowEngineTest, ShowsTheStatusBarAndPaintsItsColor) {
    test::LuaFixture fixture({{"haylen.json", R"({"window": {"statusBar": "light", "statusBarColor": "#102030"}})"}});
    haylen::test::TestDevice& host = fixture.device();
    EXPECT_EQ(host.getStatusBar(), haylen::platform::Window::StatusBar::Light);
    EXPECT_EQ(fixture.engine().getStatusBarColor(), haylen::math::Color::fromHex(0xFF102030U));
    fixture.frames(1);
    const std::size_t canvases = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().canvases;

    host.setStatusBarHeight(90.0F);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().canvases, canvases + 1);

    fixture.engine().getWindow().setStatusBar(haylen::platform::Window::StatusBar::Hidden);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().canvases, canvases);

    fixture.engine().getWindow().setStatusBar(haylen::platform::Window::StatusBar::Dark);
    fixture.engine().setStatusBarColor(std::nullopt);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().canvases, canvases);
}

TEST_F(WindowEngineTest, KeepsAWindowThatOpenedOpaqueOpaque) {
    test::LuaFixture fixture;
    EXPECT_FALSE(fixture.device().canBeTransparent());
    EXPECT_FALSE(fixture.device().isTransparent());
    EXPECT_THROW(fixture.engine().getWindow().setTransparent(true), std::logic_error);
    EXPECT_NO_THROW(fixture.engine().getWindow().setTransparent(false));
}

// Whatever the clear color and the blends, an opaque window clears to alpha 1 and draws no alpha, while a transparent one clears to the clear color and blends its alpha.
TEST_F(WindowEngineTest, KeepsTheAlphaOfOpaqueWindowsAtOne) {
    test::LuaFixture fixture({
        {"haylen.json", R"({"window": {"transparent": true}, "clearColor": "#00000000"})"},
        {"source/main.lua", "local graphics2d = require('haylen.graphics2d') local camera = graphics2d.newCamera() "
                            "require('haylen.scene').push({render = function() "
                            "graphics2d.beginWorld(camera, {ambientLight = '#FF808080', postProcess = {fade = '#40FFFFFF'}}) graphics2d.drawRect({0, 0, 100, 100}, '#80FF0000') "
                            "graphics2d.beginScreen() graphics2d.drawRect({0, 0, 50, 50}, '#40FFFFFF', {blend = 'additive'}) graphics2d.drawText(nil, 'Gold', 10, 10) end})"},
    });
    fixture.frames(2);
    std::vector<haylen::gpu::NullDevice::PassRecord> passes = getSwapchainPasses(fixture);
    ASSERT_FALSE(passes.empty());
    EXPECT_EQ(passes.front().clear.a, 0.0F);
    std::vector<haylen::gpu::Device::ColorMask> masks = getMasks(passes);
    ASSERT_FALSE(masks.empty());

    for (const haylen::gpu::Device::ColorMask mask : masks) {
        EXPECT_EQ(mask, haylen::gpu::Device::ColorMask::All);
    }

    fixture.engine().getWindow().setTransparent(false);
    fixture.frames(2);
    passes = getSwapchainPasses(fixture);
    ASSERT_FALSE(passes.empty());
    EXPECT_EQ(passes.front().clear.a, 1.0F);
    masks = getMasks(passes);
    ASSERT_GE(masks.size(), 3U);

    for (const haylen::gpu::Device::ColorMask mask : masks) {
        EXPECT_EQ(mask, haylen::gpu::Device::ColorMask::Rgb);
    }
}

TEST_F(WindowEngineTest, PublishesMoves) {
    test::LuaFixture fixture;
    fixture.runLua("events = require('haylen.events') heard = {} "
                   "events.on('windowMoved', function(info) heard[#heard + 1] = 'moved ' .. info.x .. ' ' .. info.y end)");

    // Platforms report every step of a move, and the app hears each new position once.
    fixture.device().setFrame({120.0F, 80.0F, 1920.0F, 1080.0F});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowMoved});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowMoved});
    fixture.device().setFrame({120.0F, 80.0F, 640.0F, 480.0F});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::WindowMoved});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "moved 120.0 80.0");
}

} // namespace haylen::lua::platform
