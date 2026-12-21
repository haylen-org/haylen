#include <gtest/gtest.h>

#include "runtime/windows/PowerStatus.hpp"

namespace haylen::platform::windows {

TEST(WindowsPowerStatusTest, ReadsTheBatteryOfThePowerStatus) {
    EXPECT_EQ(PowerStatus::toBattery(1, 255, 255), platform::Battery{});
    EXPECT_EQ(PowerStatus::toBattery(1, 128, 255), platform::Battery{.state = platform::Battery::State::None});
    EXPECT_EQ(PowerStatus::toBattery(0, 2, 18), (platform::Battery{.level = 0.18F, .state = platform::Battery::State::Discharging}));
    EXPECT_EQ(PowerStatus::toBattery(1, 1 | 8, 64), (platform::Battery{.level = 0.64F, .charging = true, .state = platform::Battery::State::Charging}));

    // A battery on mains power that does not charge is full, or held below full by the power settings.
    EXPECT_EQ(PowerStatus::toBattery(1, 1, 100), (platform::Battery{.level = 1.0F, .state = platform::Battery::State::Full}));
    EXPECT_EQ(PowerStatus::toBattery(1, 1, 80), (platform::Battery{.level = 0.8F, .state = platform::Battery::State::Full}));

    // An unknown line status or percentage leaves the state or the level unknown.
    EXPECT_EQ(PowerStatus::toBattery(255, 1, 90), (platform::Battery{.level = 0.9F, .state = platform::Battery::State::Unknown}));
    EXPECT_EQ(PowerStatus::toBattery(0, 0, 255), platform::Battery{.state = platform::Battery::State::Discharging});
}

} // namespace haylen::platform::windows
