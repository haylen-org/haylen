#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SafeAreaSimulation.hpp"
#include "platform/NativeOverlays.hpp"
#include "support/EventLog.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::platform {

TEST(ReservedInsetsTest, WidensTheSafeAreaAndPublishesEveryChange) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    haylen::platform::NativeOverlays& views = fixture.device().getNativeOverlays();
    std::vector<std::string> log;
    const test::EventLog events(engine, log, {"windowSafeAreaChanged"});
    fixture.device().setSafeAreaInsets({.top = 40.0F});
    fixture.frames(1);
    log.clear();

    // Each edge takes the device inset or the largest reservation, whichever is larger.
    views.reserveInsets("banner", {.bottom = 100.0F});
    views.reserveInsets("toolbar", {.top = 20.0F, .bottom = 150.0F});
    EXPECT_EQ(engine.getReservedInsets(), haylen::math::Insets{}) << "The engine takes the reservations at the start of a frame.";
    fixture.frames(1);
    EXPECT_EQ(engine.getReservedInsets(), (haylen::math::Insets{.top = 20.0F, .bottom = 150.0F}));
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getSafeRect(), (haylen::math::Rect2D{0.0F, 40.0F, 1920.0F, 890.0F}));
    EXPECT_EQ(log, (std::vector<std::string>{R"(windowSafeAreaChanged {"height":890.0,"width":1920.0,"x":0.0,"y":40.0})"}));

    // Releasing a view gives its edge back, and a reservation inside the device inset changes nothing.
    views.releaseInsets("toolbar");
    fixture.frames(1);
    views.reserveInsets("status", {.top = 30.0F});
    fixture.frames(1);
    views.releaseInsets("banner");
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{R"(windowSafeAreaChanged {"height":890.0,"width":1920.0,"x":0.0,"y":40.0})", R"(windowSafeAreaChanged {"height":940.0,"width":1920.0,"x":0.0,"y":40.0})", R"(windowSafeAreaChanged {"height":1040.0,"width":1920.0,"x":0.0,"y":40.0})"}));

    // A simulated safe area grows by the reservations too.
    views.reserveInsets("banner", {.bottom = 100.0F});
    engine.setSafeAreaSimulation(haylen::platform::SafeAreaSimulation::fromJson(haylen::core::Json::array({0, 0, 10, 0})));
    fixture.frames(1);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getSafeRect(), (haylen::math::Rect2D{0.0F, 30.0F, 1920.0F, 950.0F}));
}

TEST(ReservedInsetsTest, ReadsTheReservationsFromLuaInDesignUnits) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "design": {"width": 960, "height": 540, "scaling": "fit"}})"}});
    fixture.device().getNativeOverlays().reserveInsets("banner", {.left = 20.0F, .bottom = 100.0F});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local insets = require('haylen.viewport').reservedInsets() return table.concat({insets.left, insets.top, insets.right, insets.bottom}, ',')"), "10.0,0.0,0.0,50.0");
    EXPECT_EQ(fixture.lua("local safe = require('haylen.viewport').safeRect() return table.concat({safe.x, safe.y, safe.width, safe.height}, ',')"), "10.0,0.0,950.0,490.0");
}

} // namespace haylen::lua::platform
