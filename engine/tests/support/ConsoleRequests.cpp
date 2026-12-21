#include "support/ConsoleRequests.hpp"

#include "platform/Process.hpp"

#include <utility>

namespace haylen::test {

ConsoleRequests::~ConsoleRequests() {
    platform::Process::getCurrent().getConsoleRelay().withdraw(this);
}

void ConsoleRequests::submit(std::string line, platform::ConsoleRelay::Reply reply) {
    platform::Process::getCurrent().getConsoleRelay().submit(std::move(line), std::move(reply), this);
}

void ConsoleRequests::requestCommands(platform::ConsoleRelay::ListReply reply) {
    platform::Process::getCurrent().getConsoleRelay().requestCommands(std::move(reply), this);
}

} // namespace haylen::test
