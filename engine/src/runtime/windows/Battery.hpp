#pragma once

#include <memory>
#include <utility>

#include "runtime/SystemObserver.hpp"
#include "runtime/windows/Messages.hpp"

namespace haylen::platform::windows {

// Follows the battery through the power status of Windows, which announces each change of the power source or the charge to every top-level window.
class Battery final : public SystemObserver, Messages::Listener {
  public:
    explicit Battery(std::shared_ptr<Messages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    static void report();
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<Messages> messages;
};

} // namespace haylen::platform::windows
