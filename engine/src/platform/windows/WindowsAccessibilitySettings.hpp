#pragma once

#include <memory>
#include <utility>

#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "platform/SystemObserver.hpp"
#include "platform/windows/WindowsMessages.hpp"

namespace haylen::platform {

// Follows the accessibility settings of the user, which change with several of the settings that Windows announces, so every announcement and every change of the system colors reads them again. A contrast theme forces its colors on every app, so the settings carry them while one is on.
class WindowsAccessibilitySettings final : public SystemObserver, WindowsMessages::Listener {
  public:
    explicit WindowsAccessibilitySettings(std::shared_ptr<WindowsMessages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

    // Reads the settings, which needs no window.
    [[nodiscard]] static AccessibilitySettings read();

  private:
    [[nodiscard]] static SystemColors readSystemColors();
    [[nodiscard]] static int getSystemColorIndex(SystemColors::Role role) noexcept;
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<WindowsMessages> messages;
};

} // namespace haylen::platform
