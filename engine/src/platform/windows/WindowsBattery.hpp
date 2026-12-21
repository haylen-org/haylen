#pragma once

#include <memory>
#include <utility>

#include "platform/SystemObserver.hpp"
#include "platform/windows/WindowsMessages.hpp"

namespace haylen::platform {

// Follows the battery through the power status of Windows, which announces each change of the power source or the charge to every top-level window.
class WindowsBattery final : public SystemObserver, WindowsMessages::Listener {
  public:
    explicit WindowsBattery(std::shared_ptr<WindowsMessages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    static void report();
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<WindowsMessages> messages;
};

} // namespace haylen::platform
