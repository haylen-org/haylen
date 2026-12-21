#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/platform/AccessibilitySettings.hpp"
#include "runtime/SystemObserver.hpp"
#include "runtime/linux/SessionBus.hpp"

namespace haylen::platform::linux {

// Follows the accessibility settings of the desktop on the session bus: the contrast and the reduced motion of the appearance namespace of the settings portal, the text scaling factor of the GNOME interface settings, which grows text of every size alike, and whether a screen reader runs, which the status of the accessibility bus tells. Without GIO, a session bus or a portal that knows a setting, it keeps its default and never changes. Linux has no setting for reduced transparency, and its higher contrast forces no colors on apps.
class AccessibilitySettings final : public SystemObserver {
  public:
    // Reads the settings once, waiting a second at most for each, and subscribes to their changes.
    void observe() override;
    void stop() override;

  private:
    static constexpr std::uint32_t kHigherContrast = 1;
    static constexpr std::uint32_t kReducedMotion = 1;
    static constexpr std::string_view kAppearance = "org.freedesktop.appearance";
    static constexpr std::string_view kInterface = "org.gnome.desktop.interface";
    static constexpr std::string_view kContrast = "contrast";
    static constexpr std::string_view kMotion = "reduced-motion";
    static constexpr std::string_view kTextScaling = "text-scaling-factor";
    static constexpr const char* kAccessibilityBus = "org.a11y.Bus";
    static constexpr const char* kAccessibilityPath = "/org/a11y/bus";
    static constexpr const char* kStatus = "org.a11y.Status";
    static constexpr const char* kScreenReader = "ScreenReaderEnabled";

    // Takes a setting of the portal into the settings and lets go of its value.
    void applySetting(std::string_view space, std::string_view key, void* value);

    // Takes whether a screen reader runs into the settings and lets go of the value.
    void applyScreenReader(void* value);

    void report();
    static void settingChanged(void* connection, const char* sender, const char* path, const char* interface, const char* signal, void* parameters, void* data);
    static void statusChanged(void* connection, const char* sender, const char* path, const char* interface, const char* signal, void* parameters, void* data);

    SessionBus bus;
    platform::AccessibilitySettings settings;
};

} // namespace haylen::platform::linux
