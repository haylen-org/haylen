#pragma once

#include <memory>
#include <utility>

#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "runtime/SystemObserver.hpp"
#include "runtime/windows/Messages.hpp"

namespace haylen::platform::windows {

// Follows the accessibility settings of the user, which change with several of the settings that Windows announces, so every announcement and every change of the system colors reads them again. A contrast theme forces its colors on every app, so the settings carry them while one is on.
class AccessibilitySettings final : public SystemObserver, Messages::Listener {
  public:
    explicit AccessibilitySettings(std::shared_ptr<Messages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

    // Reads the settings, which needs no window.
    [[nodiscard]] static platform::AccessibilitySettings read();

  private:
    [[nodiscard]] static SystemColors readSystemColors();
    [[nodiscard]] static int getSystemColorIndex(SystemColors::Role role) noexcept;
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<Messages> messages;
};

} // namespace haylen::platform::windows
