#include "runtime/windows/PowerStatus.hpp"

namespace haylen::platform::windows {

// A battery on mains power that does not charge, as one that is full or held below full by the power settings, counts as full, as on the other desktops.
platform::Battery PowerStatus::toBattery(std::uint8_t lineStatus, std::uint8_t flags, std::uint8_t percent) {
    if (flags == kUnknown) {
        return {};
    }

    if ((flags & kNoBattery) != 0) {
        return {.state = platform::Battery::State::None};
    }

    platform::Battery battery;
    if (percent <= 100) {
        battery.level = static_cast<float>(percent) / 100.0F;
    }

    if ((flags & kCharging) != 0) {
        battery.charging = true;
        battery.state = platform::Battery::State::Charging;
    } else if (lineStatus == kOnline) {
        battery.state = platform::Battery::State::Full;
    } else if (lineStatus == kOffline) {
        battery.state = platform::Battery::State::Discharging;
    }

    return battery;
}

} // namespace haylen::platform::windows
