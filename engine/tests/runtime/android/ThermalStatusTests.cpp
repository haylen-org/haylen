#include <gtest/gtest.h>

#include "runtime/android/ThermalStatus.hpp"

namespace haylen::platform::android {

TEST(AndroidThermalStatusTest, ReadsTheThermalStatusOfThePowerManager) {
    EXPECT_EQ(ThermalStatus::toThermalState(0), ThermalState::Nominal);
    EXPECT_EQ(ThermalStatus::toThermalState(1), ThermalState::Fair);
    EXPECT_EQ(ThermalStatus::toThermalState(2), ThermalState::Fair);
    EXPECT_EQ(ThermalStatus::toThermalState(3), ThermalState::Serious);
    EXPECT_EQ(ThermalStatus::toThermalState(4), ThermalState::Critical);
    EXPECT_EQ(ThermalStatus::toThermalState(5), ThermalState::Critical);
    EXPECT_EQ(ThermalStatus::toThermalState(6), ThermalState::Critical);
    EXPECT_EQ(ThermalStatus::toThermalState(7), ThermalState::Unknown);
    EXPECT_EQ(ThermalStatus::toThermalState(-1), ThermalState::Unknown);
}

} // namespace haylen::platform::android
