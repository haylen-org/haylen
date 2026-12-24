#include "runtime/linux/AccessibilitySettings.hpp"

#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::linux {

// The subscriptions come before the first reads, so a change in between is never lost.
void AccessibilitySettings::observe() {
    if (!bus.open()) {
        return;
    }

    bus.subscribeSettings(nullptr, &settingChanged, this);
    bus.subscribeProperties(kAccessibilityBus, kAccessibilityPath, kStatus, &statusChanged, this);
    for (const auto& [space, key] : {std::pair{kAppearance, kContrast}, std::pair{kAppearance, kMotion}, std::pair{kInterface, kTextScaling}}) {
        if (void* value = bus.readSetting(space, key); value != nullptr) {
            applySetting(space, key, value);
        }
    }

    if (void* value = bus.readProperty(kAccessibilityBus, kAccessibilityPath, kStatus, kScreenReader); value != nullptr) {
        applyScreenReader(value);
    }

    report();
}

void AccessibilitySettings::stop() {
    bus.close();
}

// The contrast is 1 for higher contrast and the reduced motion is 1 when the person wants less motion.
void AccessibilitySettings::applySetting(std::string_view space, std::string_view key, void* value) {
    const bool number = bus.isOfType(value, "u");
    if (space == kAppearance && key == kContrast && number) {
        settings.highContrast = bus.getUint32(value) == kHigherContrast;
    } else if (space == kAppearance && key == kMotion && number) {
        settings.reducedMotion = bus.getUint32(value) == kReducedMotion;
    } else if (space == kInterface && key == kTextScaling && bus.isOfType(value, "d")) {
        settings.textCurve = TextCurve::uniform(static_cast<float>(bus.getDouble(value)));
        settings.textScale = settings.textCurve.getFactor();
    }

    bus.unref(value);
}

void AccessibilitySettings::applyScreenReader(void* value) {
    if (bus.isOfType(value, "b")) {
        settings.screenReader = bus.getBoolean(value);
    }

    bus.unref(value);
}

void AccessibilitySettings::report() {
    Process::getCurrent().getSystemState().reportAccessibilitySettings(settings);
}

void AccessibilitySettings::settingChanged(void*, const char*, const char*, const char*, const char*, void* parameters, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto& observer = *static_cast<AccessibilitySettings*>(data);
        const SessionBus::SettingChange change = observer.bus.readSettingChange(parameters);
        observer.applySetting(change.space, change.key, change.value);
        observer.report();
    });
    // clang-format on
}

// An assistive technology that runs turns `IsEnabled` on, and only a screen reader also turns `ScreenReaderEnabled` on.
void AccessibilitySettings::statusChanged(void*, const char*, const char*, const char*, const char*, void* parameters, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto& observer = *static_cast<AccessibilitySettings*>(data);
        for (const auto& [name, value] : observer.bus.readChangedProperties(parameters)) {
            if (name == kScreenReader) {
                observer.applyScreenReader(value);
            } else {
                observer.bus.unref(value);
            }
        }

        observer.report();
    });
    // clang-format on
}

} // namespace haylen::platform::linux
