#pragma once

#include <cstdint>

#include "haylen/core/Log.hpp"

namespace haylen::test {

// Hears every printed line while it lives, so a test that returns early, through a failed assertion or an exception, leaves no listener that writes into what the test held. A test that reads what the listener gathered while the engine may still print stops it first.
class LogListener final {
  public:
    explicit LogListener(core::Log::Listener listener);
    ~LogListener();
    LogListener(const LogListener&) = delete;
    LogListener& operator=(const LogListener&) = delete;

    void stop();

  private:
    std::uint64_t id = 0;
    bool listening = true;
};

} // namespace haylen::test
