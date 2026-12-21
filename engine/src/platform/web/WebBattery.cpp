#include "platform/web/WebBattery.hpp"

#include "haylen/platform/Battery.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

WebBattery::WebBattery() : WebSystemObserver("battery") {}

void WebBattery::report(double level, bool charging, bool full) {
    Battery battery{.level = static_cast<float>(level)};
    if (full) {
        battery.state = Battery::State::Full;
    } else if (charging) {
        battery.charging = true;
        battery.state = Battery::State::Charging;
    } else {
        battery.state = Battery::State::Discharging;
    }

    Process::getCurrent().getSystemState().reportBattery(battery);
}

} // namespace haylen::platform
