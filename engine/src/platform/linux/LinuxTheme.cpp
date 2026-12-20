#include "platform/linux/LinuxTheme.hpp"

#include "haylen/platform/Theme.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

// The subscription comes before the first read, so a change in between is never lost.
void LinuxTheme::observe() {
    if (!bus.open()) {
        return;
    }

    bus.subscribeSettings(kAppearance, &settingChanged, this);
    if (void* value = bus.readSetting(kAppearance, kColorScheme); value != nullptr) {
        apply(value);
    }
}

void LinuxTheme::stop() {
    bus.close();
}

void LinuxTheme::apply(void* value) {
    if (bus.isOfType(value, "u")) {
        Process::getCurrent().getSystemState().reportTheme(bus.getUint32(value) == kPreferDark ? Theme::Dark : Theme::Light);
    }

    bus.unref(value);
}

void LinuxTheme::settingChanged(void*, const char*, const char*, const char*, const char*, void* parameters, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto& theme = *static_cast<LinuxTheme*>(data);
        const LinuxSessionBus::SettingChange change = theme.bus.readSettingChange(parameters);
        if (change.key == kColorScheme) {
            theme.apply(change.value);
        } else {
            theme.bus.unref(change.value);
        }
    });
    // clang-format on
}

} // namespace haylen::platform
