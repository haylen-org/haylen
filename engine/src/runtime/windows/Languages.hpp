#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "runtime/SystemObserver.hpp"
#include "runtime/windows/Messages.hpp"

namespace haylen::platform::windows {

// Follows the preferred languages of the display, which change with the regional and language settings that Windows announces as the international settings.
class Languages final : public SystemObserver, Messages::Listener {
  public:
    explicit Languages(std::shared_ptr<Messages> value) : messages(std::move(value)) {}

    void observe() override;
    void stop() override;

  private:
    [[nodiscard]] static std::vector<std::string> read();
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<Messages> messages;
};

} // namespace haylen::platform::windows
