#include "debug/ConsoleService.hpp"

#include <utility>

#include "haylen/debug/Console.hpp"
#include "haylen/debug/DebugPlugin.hpp"

namespace haylen::debug {

ConsoleClient::Result ConsoleService::run(std::string_view line) noexcept {
    Console::Result result = plugin.getConsole().run(line);
    output = std::move(result.output);
    return {.ok = result.ok, .output = output};
}

} // namespace haylen::debug
