#pragma once

#include <cstdint>
#include <string>

#include "haylen/core/Lifetime.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

// The console commands that reach the apps that an app runs inside it: the list of the embedded apps with their state and what their last run leaked, and a line that runs on the console of one of them, so the terminal of a development run looks into every embedded app through the app around it.
class RuntimeCommands final {
  public:
    RuntimeCommands() = delete;

    [[nodiscard]] static std::string describe(core::Engine& engine);

    // Hands the line to the console of the embedded app of the number, whose answer goes to the log. Throws `std::invalid_argument` when no embedded app has the number, and `std::logic_error` while the app does not run.
    static void run(core::Engine& engine, std::int64_t id, std::string line, const core::Lifetime& owner);
};

} // namespace haylen::debug
