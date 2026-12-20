#pragma once

#include <cstdint>
#include <string_view>

#include "platform/SystemObserver.hpp"
#include "platform/linux/LinuxSessionBus.hpp"

namespace haylen::platform {

// Follows the color scheme of the desktop through the settings portal, which tells whether the person prefers dark colors. Without GIO, a session bus or a portal that knows the setting, the theme stays light.
class LinuxTheme final : public SystemObserver {
  public:
    // Reads the color scheme, waiting a second at most for the portal, and subscribes to its changes.
    void observe() override;
    void stop() override;

  private:
    static constexpr std::uint32_t kPreferDark = 1;
    static constexpr const char* kAppearance = "org.freedesktop.appearance";
    static constexpr std::string_view kColorScheme = "color-scheme";

    // Reports the color scheme of a value, which it lets go of.
    void apply(void* value);
    static void settingChanged(void* connection, const char* sender, const char* path, const char* interface, const char* signal, void* parameters, void* data);

    LinuxSessionBus bus;
};

} // namespace haylen::platform
