#include <gtest/gtest.h>

#include <cstdint>
#include <utility>
#include <vector>

#include "haylen/platform/Battery.hpp"
#include "platform/linux/LinuxBatteryReader.hpp"

namespace haylen::platform {

TEST(LinuxBatteryReaderTest, ReadsTheBatteryOfTheDisplayDeviceOfUPower) {
    EXPECT_EQ(LinuxBatteryReader::read({}), Battery{.state = Battery::State::None});
    EXPECT_EQ(LinuxBatteryReader::read({.present = false, .type = 2, .state = 2, .percentage = 76.0}), Battery{.state = Battery::State::None});

    // A display device that sums up a mouse or a power supply is no battery of the computer.
    EXPECT_EQ(LinuxBatteryReader::read({.present = true, .type = 1, .state = 0, .percentage = 0.0}), Battery{.state = Battery::State::None});

    const std::vector<std::pair<std::uint32_t, Battery>> states{
        {0, {.level = 0.76F, .state = Battery::State::Unknown}}, {1, {.level = 0.76F, .charging = true, .state = Battery::State::Charging}}, {2, {.level = 0.76F, .state = Battery::State::Discharging}}, {3, {.level = 0.76F, .state = Battery::State::Discharging}}, {4, {.level = 0.76F, .state = Battery::State::Full}}, {5, {.level = 0.76F, .state = Battery::State::Full}}, {6, {.level = 0.76F, .state = Battery::State::Discharging}},
    };

    for (const auto& [state, battery] : states) {
        EXPECT_EQ(LinuxBatteryReader::read({.present = true, .type = 2, .state = state, .percentage = 76.0}), battery) << state;
    }

    // A percentage outside the range leaves the level unknown.
    EXPECT_FALSE(LinuxBatteryReader::read({.present = true, .type = 2, .state = 2, .percentage = 140.0}).level);
    EXPECT_FALSE(LinuxBatteryReader::read({.present = true, .type = 2, .state = 2, .percentage = -1.0}).level);
}

} // namespace haylen::platform
