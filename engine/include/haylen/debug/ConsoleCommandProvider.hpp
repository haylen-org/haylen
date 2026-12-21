// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `9b51605dbea1d6eb2646bf4a69b567055b4a1b095e1ee1ddc4966e684aacbd78`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/ConsoleCommandClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.ConsoleCommand`, whose object fills the table of the contract with the functions of the class.
class ConsoleCommandProvider {
  public:
    virtual ~ConsoleCommandProvider() = default;

    ConsoleCommandProvider(const ConsoleCommandProvider&) = delete;
    ConsoleCommandProvider& operator=(const ConsoleCommandProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ConsoleCommandClient getClient() noexcept {
        return ConsoleCommandClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view run(std::string_view arguments) = 0;

  protected:
    ConsoleCommandProvider() = default;

  private:
    static HaylenResult runEntry(void* self, HaylenString arguments, HaylenString* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ConsoleCommandClient::kName, "run", {}}, [&] { *result = core::ContractValues::toC(static_cast<ConsoleCommandProvider*>(self)->run(core::ContractValues::fromC(arguments))); });
    }

    [[nodiscard]] static const HaylenDebugConsoleCommandTable& getTable() noexcept {
        static constexpr HaylenDebugConsoleCommandTable table{.run = &ConsoleCommandProvider::runEntry};
        return table;
    }
};

} // namespace haylen::debug
