#pragma once

#include <string>

#include "platform/ConsoleRelay.hpp"

namespace haylen::test {

// Submits lines and requests for the list of commands to the console relay as their owner, and withdraws what no frame took once it goes, so a request that a test gave up on never answers into what the test held, or reaches the engine of a later test.
class ConsoleRequests final {
  public:
    ConsoleRequests() = default;
    ~ConsoleRequests();
    ConsoleRequests(const ConsoleRequests&) = delete;
    ConsoleRequests& operator=(const ConsoleRequests&) = delete;

    void submit(std::string line, platform::ConsoleRelay::Reply reply);
    void requestCommands(platform::ConsoleRelay::ListReply reply);
};

} // namespace haylen::test
