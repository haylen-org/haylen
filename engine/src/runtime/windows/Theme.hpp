#pragma once

#include <memory>
#include <utility>

#include "haylen/platform/Theme.hpp"
#include "runtime/SystemObserver.hpp"
#include "runtime/windows/Messages.hpp"

namespace haylen::platform::windows {

// Follows the app theme of the personalization settings, which Windows announces as the immersive color set. Windows versions without the setting show light apps.
class Theme final : public SystemObserver, Messages::Listener {
  public:
    explicit Theme(std::shared_ptr<Messages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    [[nodiscard]] static platform::Theme read();
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<Messages> messages;
};

} // namespace haylen::platform::windows
