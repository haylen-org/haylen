#include <gtest/gtest.h>

#include <cstdint>
#include <utility>
#include <vector>

#include "haylen/platform/Battery.hpp"
#include "runtime/linux/BatteryReader.hpp"

namespace haylen::platform::linux {

TEST(LinuxBatteryReaderTest, ReadsTheBatteryOfTheDisplayDeviceOfUPower) {
    EXPECT_EQ(BatteryReader::read({}), platform::Battery{.state = platform::Battery::State::None});
    EXPECT_EQ(BatteryReader::read({.present = false, .type = 2, .state = 2, .percentage = 76.0}), platform::Battery{.state = platform::Battery::State::None});

    // A display device that sums up a mouse or a power supply is no battery of the computer.
    EXPECT_EQ(BatteryReader::read({.present = true, .type = 1, .state = 0, .percentage = 0.0}), platform::Battery{.state = platform::Battery::State::None});

    const std::vector<std::pair<std::uint32_t, platform::Battery>> states{
        {0, {.level = 0.76F, .state = platform::Battery::State::Unknown}}, {1, {.level = 0.76F, .charging = true, .state = platform::Battery::State::Charging}}, {2, {.level = 0.76F, .state = platform::Battery::State::Discharging}}, {3, {.level = 0.76F, .state = platform::Battery::State::Discharging}}, {4, {.level = 0.76F, .state = platform::Battery::State::Full}}, {5, {.level = 0.76F, .state = platform::Battery::State::Full}}, {6, {.level = 0.76F, .state = platform::Battery::State::Discharging}},
    };

    for (const auto& [state, battery] : states) {
        EXPECT_EQ(BatteryReader::read({.present = true, .type = 2, .state = state, .percentage = 76.0}), battery) << state;
    }

    // A percentage outside the range leaves the level unknown.
    EXPECT_FALSE(BatteryReader::read({.present = true, .type = 2, .state = 2, .percentage = 140.0}).level);
    EXPECT_FALSE(BatteryReader::read({.present = true, .type = 2, .state = 2, .percentage = -1.0}).level);
}

} // namespace haylen::platform::linux
