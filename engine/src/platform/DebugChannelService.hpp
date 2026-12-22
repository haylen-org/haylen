#pragma once

#include <chrono>
#include <string_view>

#include "haylen/platform/DebugChannelProvider.hpp"

namespace haylen::platform {

class DevelopmentSession;

// The provider of `haylen.platform.DebugChannel`, which carries the messages of the debugger of a language runtime to its client through the development session, and pumps the session while the runtime halts the app. Outside development the messages go nowhere and the frames never halt.
class DebugChannelService final : public DebugChannelProvider {
  public:
    explicit DebugChannelService(DevelopmentSession* developmentSession) noexcept : session(developmentSession) {}

    void send(std::string_view message) override;
    [[nodiscard]] bool canHalt() noexcept override;
    [[nodiscard]] bool pumpHalted() override;

  private:
    // How long a call that pumps a halt waits before it answers.
    static constexpr std::chrono::milliseconds kHaltPoll{10};

    DevelopmentSession* session;
};

} // namespace haylen::platform
