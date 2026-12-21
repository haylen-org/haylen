#pragma once

#include <string>
#include <string_view>

#include "haylen/debug/ConsoleClient.hpp"
#include "haylen/debug/ConsoleProvider.hpp"

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.Console`, which runs a line in the developer console of the debug plugin for a plugin of any language.
class ConsoleService final : public ConsoleProvider {
  public:
    explicit ConsoleService(DebugPlugin& target) noexcept : plugin(target) {}

    [[nodiscard]] ConsoleClient::Result run(std::string_view line) noexcept override;

  private:
    DebugPlugin& plugin;

    // The text of the last line, which the result points into until the next call.
    std::string output;
};

} // namespace haylen::debug
