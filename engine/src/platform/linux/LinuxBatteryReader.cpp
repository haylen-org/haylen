#include "platform/linux/LinuxBatteryReader.hpp"

namespace haylen::platform {

// A battery on mains power that holds its charge below full, as charge thresholds do, waits to charge, which counts as full, as on the other desktops.
Battery LinuxBatteryReader::read(const Device& device) {
    if (!device.present || device.type != kBatteryType) {
        return {.state = Battery::State::None};
    }

    Battery battery;
    if (device.percentage >= 0.0 && device.percentage <= 100.0) {
        battery.level = static_cast<float>(device.percentage / 100.0);
    }

    if (device.state == kCharging) {
        battery.charging = true;
        battery.state = Battery::State::Charging;
    } else if (device.state == kDischarging || device.state == kEmpty || device.state == kPendingDischarge) {
        battery.state = Battery::State::Discharging;
    } else if (device.state == kFullyCharged || device.state == kPendingCharge) {
        battery.state = Battery::State::Full;
    }

    return battery;
}

} // namespace haylen::platform
