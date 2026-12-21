// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `6c942ccdf9b022dc363f8f6bef9819328e11e117f2af806c57d7ba4a624716cd`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/ConsoleClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Console`, whose object fills the table of the contract with the functions of the class.
class ConsoleProvider {
  public:
    virtual ~ConsoleProvider() = default;

    ConsoleProvider(const ConsoleProvider&) = delete;
    ConsoleProvider& operator=(const ConsoleProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ConsoleClient getClient() noexcept {
        return ConsoleClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ConsoleClient::Result run(std::string_view line) noexcept = 0;

  protected:
    ConsoleProvider() = default;

  private:
    static void runEntry(void* self, HaylenString line, HaylenDebugConsoleResult* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ConsoleClient::kName, "run", {}}, [&]() noexcept { *result = ConsoleClient::Result::toC(static_cast<ConsoleProvider*>(self)->run(haylen::core::ContractValues::fromC(line))); });
    }

    [[nodiscard]] static const HaylenDebugConsoleTable& getTable() noexcept {
        static constexpr HaylenDebugConsoleTable table{.run = &ConsoleProvider::runEntry};
        return table;
    }
};

} // namespace haylen::debug
