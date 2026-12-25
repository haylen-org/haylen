#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Stats.hpp"
#include "haylen/math/Color.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/MonitorReader.hpp"

namespace haylen::debug {

TEST(StatsTest, MonitorConnectionsRemoveAndHoldMonitors) {
    test::EngineFixture fixture;
    DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    int calls = 0;
    core::Connection connection = plugin.addMonitor("enemies", [&calls] { return ++calls; });
    fixture.frames(1);
    connection.setBlocked(true);
    fixture.frames(2);
    EXPECT_TRUE(connection.isBlocked());
    connection.setBlocked(false);
    fixture.frames(1);
    EXPECT_EQ(test::MonitorReader::history(*test::MonitorReader::list(plugin)[0]), (std::vector<float>{1.0F, 2.0F}));

    // A replaced monitor ends its connection, so disconnecting it leaves the replacement alone.
    core::Connection replacement = plugin.addMonitor("enemies", [] { return 5.0; });
    EXPECT_FALSE(connection.isConnected());
    connection.disconnect();
    ASSERT_EQ(test::MonitorReader::list(plugin).size(), 1U);
    replacement.disconnect();
    EXPECT_TRUE(test::MonitorReader::list(plugin).empty());
    EXPECT_FALSE(replacement.isConnected());

    // A sampler that returns nothing skips the frame and keeps the last value.
    plugin.addMonitor("even", [&calls]() -> std::optional<double> { return ++calls % 2 == 0 ? std::optional<double>(calls) : std::nullopt; });
    fixture.frames(4);
    EXPECT_EQ(test::MonitorReader::history(*test::MonitorReader::list(plugin)[0]).size(), 2U);
    EXPECT_EQ(test::MonitorReader::list(plugin)[0]->getValue(), 6.0);
}

TEST(StatsTest, StartsWithTheModeOfHaylenJson) {
    test::EngineFixture fixture({{"haylen.json", R"({"name": "Stats", "debug": {"stats": "compact", "objectEvents": true}})"}});
    DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    EXPECT_EQ(plugin.getStatsMode(), StatsDisplay::Mode::Compact);
    EXPECT_TRUE(plugin.hasObjectEvents());
    EXPECT_EQ(fixture.engine().getConfig().toJson()["debug"]["stats"], "compact");
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"debug": {"stats": "loud"}})"))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"debug": {"graphs": true}})"))), std::invalid_argument);
    EXPECT_EQ(plugin.getStatsDisplay().getItems(), StatsDisplay::getDefaultItems());
}

// The items of the compact display come from the list of the app, which also writes back.
TEST(StatsTest, StartsWithTheItemsOfHaylenJson) {
    test::EngineFixture picked({{"haylen.json", R"({"name": "Stats", "debug": {"statsItems": ["physics3d", "frameRate", "Enemies"]}})"}});
    StatsDisplay& display = picked.engine().getService<DebugPlugin>().getStatsDisplay();
    EXPECT_EQ(display.getItems(), (std::vector<std::string>{"physics3d", "frameRate", "Enemies"}));
    EXPECT_EQ(picked.engine().getConfig().toJson()["debug"]["statsItems"], core::Json::parse(R"(["physics3d", "frameRate", "Enemies"])"));
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"debug": {"statsItems": [""]}})"))), std::invalid_argument);
}

// The compact display draws with the renderer on top of everything, and the full overlay draws the window with every section open.
TEST(StatsTest, DrawsTheCompactDisplayAboveTheErrorScreen) {
    test::EngineFixture fixture;
    DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    fixture.engine().reportError("broken on purpose");
    fixture.frames(2);
    const std::size_t failed = fixture.engine().getService<graphics2d::Renderer2D>().getStats().instances;
    plugin.setStatsMode(StatsDisplay::Mode::Compact);
    fixture.frames(2);
    EXPECT_GT(fixture.engine().getService<graphics2d::Renderer2D>().getStats().instances, failed);
}

// The compact display keeps its lines while the numbers stay, and the monitors and drawings walk copies they keep, so those frames allocate no more than frames without them.
TEST(StatsTest, DrawsTheCompactDisplayWithoutAllocating) {
    test::EngineFixture fixture;
    DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    // clang-format off
    const auto measure = [&fixture] {
        fixture.frames(5, 1.0 / 240.0);
        const test::AllocationTracker tracker;
        fixture.frames(10, 1.0 / 240.0);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t quiet = measure();

    const core::Connection monitor = plugin.addMonitor("frames", [] { return std::optional(1.0); });
    const core::Connection drawer = plugin.addDrawer("marks", [](const DebugDrawClient& target) { target.drawLine({0.0F, 0.0F, 0.0F}, {4.0F, 4.0F, 0.0F}, 1.0F, math::Color::white()); });
    plugin.setDrawing("marks", true);
    plugin.setStatsMode(StatsDisplay::Mode::Compact);
    for (const auto& [name, item] : core::EnumNames<StatsDisplay::Item>::kNames) {
        plugin.getStatsDisplay().setShowing(name, true);
    }

    plugin.getStatsDisplay().setShowing("frames", true);

    EXPECT_EQ(measure(), quiet);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A monitor whose owner ended samples no more and leaves after the next frame, while a monitor without an owner stays until its connection ends.
TEST(StatsTest, AMonitorWhoseOwnerEndedLeavesAndOneWithoutAnOwnerStays) {
    test::EngineFixture fixture;
    DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    core::LifetimeSource owner;
    int samples = 0;
    int unownedSamples = 0;
    const core::Connection monitor = plugin.addMonitor("owned", [&samples] { return ++samples * 1.0; }, owner.getLifetime());
    core::Connection unowned = plugin.addMonitor("unowned", [&unownedSamples] { return ++unownedSamples * 1.0; });
    fixture.frames(2);
    EXPECT_EQ(samples, 2);
    EXPECT_EQ(unownedSamples, 2);

    owner.end();
    fixture.frames(2);
    EXPECT_EQ(samples, 2);
    EXPECT_EQ(unownedSamples, 4);
    ASSERT_EQ(test::MonitorReader::list(plugin).size(), 1U);
    EXPECT_EQ(test::MonitorReader::list(plugin)[0]->getName(), "unowned");
    EXPECT_FALSE(monitor.isConnected());
    EXPECT_TRUE(unowned.isConnected());

    unowned.disconnect();
    EXPECT_TRUE(test::MonitorReader::list(plugin).empty());
}

} // namespace haylen::debug
