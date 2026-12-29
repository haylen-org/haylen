// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `98a93aabd703478399e621e04ddf9534e57ca25beb9b0e2e990833fbc19fb3e1`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ConsoleProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ConsoleProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ConsoleClient getInner() const noexcept {
        return ConsoleClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ConsoleClient::Result run(std::string_view line) noexcept = 0;

  protected:
    ConsoleProvider() = default;

  private:
    HaylenObject inner{};

    static void runEntry(void* self, HaylenString line, HaylenDebugConsoleResult* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ConsoleClient::kName, "run", {}}, [&]() noexcept { *result = ConsoleClient::Result::toC(static_cast<ConsoleProvider*>(self)->run(haylen::core::ContractValues::fromC(line))); });
    }

    [[nodiscard]] static const HaylenDebugConsoleTable& getTable() noexcept {
        static constexpr HaylenDebugConsoleTable table{.run = &ConsoleProvider::runEntry};
        return table;
    }
};

} // namespace haylen::debug
