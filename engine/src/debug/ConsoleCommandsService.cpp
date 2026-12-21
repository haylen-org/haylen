#include "debug/ConsoleCommandsService.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/DebugPlugin.hpp"

namespace haylen::debug {

HaylenHandle ConsoleCommandsService::add(std::string_view name, std::string_view help, std::span<const HaylenString> parameters, ConsoleCommandClient command, HaylenOwner owner) {
    if (!command.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The console command \"{}\" needs the object that runs it.", name));
    }

    // Each kind is a name of the console, with a question mark after it for an argument that the line may leave out.
    std::vector<Console::Parameter> kinds;
    kinds.reserve(parameters.size());
    for (const HaylenString parameter : parameters) {
        std::string_view kind = core::ContractValues::fromC(parameter);
        const bool optional = kind.ends_with('?');
        if (optional) {
            kind.remove_suffix(1);
        }

        const std::optional<Console::Kind> found = core::EnumNames<Console::Kind>::fromName(kind);
        if (!found) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The console command \"{}\" takes arguments of the kinds \"integer\", \"number\", \"string\", \"boolean\" and \"text\", not \"{}\".", name, kind));
        }

        kinds.push_back({.kind = *found, .optional = optional});
    }

    // clang-format off
    Console::Command added{.name = std::string(name), .help = std::string(help), .parameters = std::move(kinds), .handler = [command](const core::Json& arguments) {
        return std::string(command.run(arguments.dump()));
    }};
    // clang-format on

    try {
        return handles.add(plugin.getConsole().addCommand(std::move(added), engine->getKernel().getLifetimes().toLifetime(owner)));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ConsoleCommandsService::remove(HaylenHandle command) {
    handles.remove(command, std::format("The console command {}", command));
}

} // namespace haylen::debug
