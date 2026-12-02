#include "support/ConsoleRequests.hpp"

#include <utility>

namespace haylen::test {

ConsoleRequests::~ConsoleRequests() {
    platform::ConsoleRelay::withdraw(this);
}

void ConsoleRequests::submit(std::string line, platform::ConsoleRelay::Reply reply) {
    platform::ConsoleRelay::submit(std::move(line), std::move(reply), this);
}

void ConsoleRequests::requestCommands(platform::ConsoleRelay::ListReply reply) {
    platform::ConsoleRelay::requestCommands(std::move(reply), this);
}

} // namespace haylen::test
