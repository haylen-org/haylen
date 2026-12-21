#include "runtime/web/Battery.hpp"

#include "haylen/platform/Battery.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::web {

Battery::Battery() : SystemObserver("battery") {}

void Battery::report(double level, bool charging, bool full) {
    platform::Battery battery{.level = static_cast<float>(level)};
    if (full) {
        battery.state = platform::Battery::State::Full;
    } else if (charging) {
        battery.charging = true;
        battery.state = platform::Battery::State::Charging;
    } else {
        battery.state = platform::Battery::State::Discharging;
    }

    Process::getCurrent().getSystemState().reportBattery(battery);
}

} // namespace haylen::platform::web
