// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `93a0a64137a2852999f2831d577c908876ce08e9ba166eb0a9ac46f9d0c0c7f7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/ConsoleCommandClient.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.ConsoleCommands`, which calls the table of its provider. The commands of the developer console, which the console checks and converts the arguments of before their handlers run.
class ConsoleCommandsClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.ConsoleCommands";

    ConsoleCommandsClient() = default;
    explicit ConsoleCommandsClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugConsoleCommandsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, std::string_view help, std::span<const HaylenString> parameters, ConsoleCommandClient command, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(help), parameters.data(), parameters.size(), command.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle command) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, command, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenDebugConsoleCommandsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
