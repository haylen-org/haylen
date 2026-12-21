#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "platform/SystemObserver.hpp"
#include "platform/windows/WindowsMessages.hpp"

namespace haylen::platform {

// Follows the preferred languages of the display, which change with the regional and language settings that Windows announces as the international settings.
class WindowsLanguages final : public SystemObserver, WindowsMessages::Listener {
  public:
    explicit WindowsLanguages(std::shared_ptr<WindowsMessages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    [[nodiscard]] static std::vector<std::string> read();
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<WindowsMessages> messages;
};

} // namespace haylen::platform
