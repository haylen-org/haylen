#include "runtime/linux/Theme.hpp"

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Theme.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::linux {

// The subscription comes before the first read, so a change in between is never lost.
void Theme::observe() {
    if (!bus.open()) {
        return;
    }

    bus.subscribeSettings(kAppearance, &settingChanged, this);
    if (void* value = bus.readSetting(kAppearance, kColorScheme); value != nullptr) {
        apply(value);
    }
}

void Theme::stop() {
    bus.close();
}

void Theme::apply(void* value) {
    if (bus.isOfType(value, "u")) {
        Process::getCurrent().getSystemState().reportTheme(bus.getUint32(value) == kPreferDark ? platform::Theme::Dark : platform::Theme::Light);
    }

    bus.unref(value);
}

void Theme::settingChanged(void*, const char*, const char*, const char*, const char*, void* parameters, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto& theme = *static_cast<Theme*>(data);
        const SessionBus::SettingChange change = theme.bus.readSettingChange(parameters);
        if (change.key == kColorScheme) {
            theme.apply(change.value);
        } else {
            theme.bus.unref(change.value);
        }
    });
    // clang-format on
}

} // namespace haylen::platform::linux
