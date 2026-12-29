#include <gtest/gtest.h>

#include <optional>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "haylen/platform/WindowRequestsClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::platform {

class WindowRequestsTest : public ::testing::Test {};

// A plugin that locks the orientation through the contract decides the lock over the app, whose own lock answers `denied`, and the window takes the lock of the app back once the owner of the plugin ends.
TEST_F(WindowRequestsTest, ALockOfAPluginHoldsOverTheLockOfTheAppUntilItsOwnerEnds) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const auto requests = engine.getClient<WindowRequestsClient>();
    const auto lifetimes = engine.getClient<core::LifetimesClient>();
    Window& window = engine.getWindow();
    window.lockOrientation(Orientation::Landscape, {});
    ASSERT_EQ(fixture.device().getOrientationLock(), Orientation::Landscape);

    const HaylenOwner owner = lifetimes.create({});
    std::optional<SystemAnswer> granted;
    requests.addOrientationLock({.owner = owner, .orientation = DeviceScreenClient::Orientation::Portrait}, ContractAnswers::make([&granted](SystemAnswer answer) { granted = answer; }));
    ASSERT_TRUE(granted.has_value());
    EXPECT_EQ(granted->state, SystemAnswer::State::Granted);
    EXPECT_EQ(fixture.device().getOrientationLock(), Orientation::Portrait);

    std::optional<SystemAnswer> held;
    window.lockOrientation(Orientation::Landscape, [&held](SystemAnswer answer) { held = answer; });
    ASSERT_TRUE(held.has_value());
    EXPECT_EQ(held->state, SystemAnswer::State::Denied);
    EXPECT_EQ(fixture.device().getOrientationLock(), Orientation::Portrait);

    lifetimes.end(owner);
    EXPECT_EQ(fixture.device().getOrientationLock(), Orientation::Landscape);
}

// Every app starts with the orientation of its own `haylen.json`, so a request that ends gives the window back to it, and an app that starts again, launches or comes back after another app never keeps the lock of the one before it.
TEST_F(WindowRequestsTest, EveryAppStartsWithTheOrientationOfItsPackage) {
    test::EngineFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "orientation": "landscape"})"}});
    const auto getLock = [&fixture] { return fixture.device().getOrientationLock(); };
    EXPECT_EQ(getLock(), Orientation::Landscape);

    core::Connection request = fixture.engine().getWindow().addOrientationLock(Orientation::Portrait, core::Lifetime(), {});
    EXPECT_EQ(getLock(), Orientation::Portrait);
    request.disconnect();
    EXPECT_EQ(getLock(), Orientation::Landscape);

    fixture.engine().getWindow().lockOrientation(Orientation::Portrait, {});
    fixture.restart();
    fixture.frames(1);
    EXPECT_EQ(getLock(), Orientation::Landscape);

    fixture.launch({{"haylen.json", R"({"name": "Test Child", "identifier": "com.haylen.app.child", "orientation": "portrait"})"}});
    EXPECT_EQ(getLock(), Orientation::Portrait);
    fixture.engine().quit();
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return !fixture.engine().isLaunched(); }));
    EXPECT_EQ(getLock(), Orientation::Landscape);
}

// The newest request decides the cursor, the status bar and the navigation bar and the fastest rate wins, a removed request leaves the values of the app, and a request that the window cannot take fails with its code.
TEST_F(WindowRequestsTest, RequestsCombineWithTheValuesOfTheAppByTheirRules) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const auto requests = engine.getClient<WindowRequestsClient>();
    Window& window = engine.getWindow();
    window.setCursor(Window::Cursor::Arrow);
    window.setStatusBar(Window::StatusBar::Hidden);
    window.setNavigationBarVisible(true);
    window.setFrameRate(30);

    const HaylenOwner owner = test::Owners::make(engine);
    const HaylenHandle cursor = requests.addCursor({.owner = owner, .cursor = WindowClient::Cursor::Crosshair});
    const HaylenHandle statusBar = requests.addStatusBar({.owner = owner, .statusBar = DeviceScreenClient::StatusBar::Dark});
    const HaylenHandle navigationBar = requests.addNavigationBar({.owner = owner, .visible = false});
    const HaylenHandle rate = requests.addFrameRate({.owner = owner, .framesPerSecond = 60});
    EXPECT_EQ(window.getCursor(), Window::Cursor::Crosshair);
    EXPECT_EQ(window.getStatusBar(), Window::StatusBar::Dark);
    EXPECT_FALSE(window.isNavigationBarVisible());
    EXPECT_EQ(window.getFrameRate(), 60);

    requests.remove(cursor);
    requests.remove(statusBar);
    requests.remove(navigationBar);
    requests.remove(rate);
    EXPECT_EQ(window.getCursor(), Window::Cursor::Arrow);
    EXPECT_EQ(window.getStatusBar(), Window::StatusBar::Hidden);
    EXPECT_TRUE(window.isNavigationBarVisible());
    EXPECT_EQ(window.getFrameRate(), 30);

    EXPECT_THROW(requests.remove(rate), core::ContractError);
    EXPECT_THROW(requests.addFrameRate({.owner = owner, .framesPerSecond = -1}), core::ContractError);
    EXPECT_THROW(requests.addMouseMode({.owner = owner, .mode = WindowClient::MouseMode::Hidden, .raw = true}, ContractAnswers::make([](SystemAnswer) {})), core::ContractError);
}

} // namespace haylen::platform
