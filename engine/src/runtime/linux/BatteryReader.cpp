#include "runtime/linux/BatteryReader.hpp"

namespace haylen::platform::linux {

// A battery on mains power that holds its charge below full, as charge thresholds do, waits to charge, which counts as full, as on the other desktops.
platform::Battery BatteryReader::read(const Device& device) {
    if (!device.present || device.type != kBatteryType) {
        return {.state = platform::Battery::State::None};
    }

    platform::Battery battery;
    if (device.percentage >= 0.0 && device.percentage <= 100.0) {
        battery.level = static_cast<float>(device.percentage / 100.0);
    }

    if (device.state == kCharging) {
        battery.charging = true;
        battery.state = platform::Battery::State::Charging;
    } else if (device.state == kDischarging || device.state == kEmpty || device.state == kPendingDischarge) {
        battery.state = platform::Battery::State::Discharging;
    } else if (device.state == kFullyCharged || device.state == kPendingCharge) {
        battery.state = platform::Battery::State::Full;
    }

    return battery;
}

} // namespace haylen::platform::linux
