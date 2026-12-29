#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "haylen/core/Log.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::debug {

TEST(DebugPluginTest, CyclesTheStatisticsAndKeepsRecentLines) {
    test::EngineFixture fixture;
    DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    core::Log::warning("wolves nearby");
    std::vector<LogLine> recent;
    plugin.readRecentLog(recent);
    ASSERT_FALSE(recent.empty());
    EXPECT_EQ(recent.back().level, core::Log::Level::Warning);
    EXPECT_NE(recent.back().message.find("wolves nearby"), std::string::npos);

    // clang-format off
    const auto press = [&](input::Key key) {
        platform::Event event;
        event.type = platform::Event::Type::KeyDown;
        event.key = key;
        fixture.engine().handleEvent(event);
        fixture.frames(1);
    };
    // clang-format on
    EXPECT_EQ(plugin.getStatsMode(), StatsDisplay::Mode::Off);
    press(input::Key::F3);
    EXPECT_EQ(plugin.getStatsMode(), StatsDisplay::Mode::Compact);
    press(input::Key::F3);
    EXPECT_EQ(plugin.getStatsMode(), StatsDisplay::Mode::Full);

    plugin.setToggleKey(input::Key::F4);
    press(input::Key::F3);
    EXPECT_EQ(plugin.getStatsMode(), StatsDisplay::Mode::Full);
    press(input::Key::F4);
    EXPECT_EQ(plugin.getStatsMode(), StatsDisplay::Mode::Off);
    plugin.setToggleKey(std::nullopt);
    press(input::Key::F4);
    EXPECT_EQ(plugin.getStatsMode(), StatsDisplay::Mode::Off);
    EXPECT_EQ(plugin.getToggleKey(), std::nullopt);

    for (std::size_t line = 0; line < DebugPlugin::kLogLines + 20; ++line) {
        core::Log::info("line {}", line);
    }

    plugin.readRecentLog(recent);
    EXPECT_EQ(recent.size(), DebugPlugin::kLogLines);
}

} // namespace haylen::debug
