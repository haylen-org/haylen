// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `82eb93ddf8765de544e11023fd01cdb16cfa4e15e6095d9758bd5cd7e70b53dc`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/ConsoleCommandClient.hpp"
#include "haylen/debug/ConsoleCommandsClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.ConsoleCommands`, whose object fills the table of the contract with the functions of the class.
class ConsoleCommandsProvider {
  public:
    virtual ~ConsoleCommandsProvider() = default;

    ConsoleCommandsProvider(const ConsoleCommandsProvider&) = delete;
    ConsoleCommandsProvider& operator=(const ConsoleCommandsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ConsoleCommandsClient getClient() noexcept {
        return ConsoleCommandsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view name, std::string_view help, std::span<const HaylenString> parameters, ConsoleCommandClient command, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle command) = 0;

  protected:
    ConsoleCommandsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenString help, const HaylenString* parameters, size_t parametersCount, HaylenObject command, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConsoleCommandsClient::kName, "add", {}}, [&] { *result = static_cast<ConsoleCommandsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(help), parametersCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(parameters, parametersCount), ConsoleCommandClient(command), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle command, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConsoleCommandsClient::kName, "remove", {}}, [&] { static_cast<ConsoleCommandsProvider*>(self)->remove(command); });
    }

    [[nodiscard]] static const HaylenDebugConsoleCommandsTable& getTable() noexcept {
        static constexpr HaylenDebugConsoleCommandsTable table{.add = &ConsoleCommandsProvider::addEntry, .remove = &ConsoleCommandsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::debug
