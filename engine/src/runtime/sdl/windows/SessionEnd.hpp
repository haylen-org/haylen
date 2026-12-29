#pragma once

#include <memory>

#include "runtime/windows/Messages.hpp"

namespace haylen::platform::sdl::windows {

// Ends the app as the session of the person ends, because the person signs out, shuts the machine down or starts it again. Windows ends the process as soon as its windows answered that message, so the app hears `appQuitRequested`, stops and saves what it keeps before the answer.
class SessionEnd final : platform::windows::Messages::Listener {
  public:
    explicit SessionEnd(std::shared_ptr<platform::windows::Messages> value);
    SessionEnd(const SessionEnd&) = delete;
    SessionEnd& operator=(const SessionEnd&) = delete;
    ~SessionEnd() override;

  private:
    void receive(UINT message, WPARAM wParam, LPARAM lParam) override;

    std::shared_ptr<platform::windows::Messages> messages;
};

} // namespace haylen::platform::sdl::windows
