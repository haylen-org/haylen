#pragma once

#include <memory>
#include <utility>

#include "haylen/platform/Theme.hpp"
#include "platform/SystemObserver.hpp"
#include "platform/windows/WindowsMessages.hpp"

namespace haylen::platform {

// Follows the app theme of the personalization settings, which Windows announces as the immersive color set. Windows versions without the setting show light apps.
class WindowsTheme final : public SystemObserver, WindowsMessages::Listener {
  public:
    explicit WindowsTheme(std::shared_ptr<WindowsMessages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    [[nodiscard]] static Theme read();
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<WindowsMessages> messages;
};

} // namespace haylen::platform
