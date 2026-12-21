// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `c1a9dc7d3259697269881ab4507ca4216da7e0e10824eda23c6c08fb236b712f`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ConsoleCommandProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ConsoleCommandProvider*>(object.self) : nullptr;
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
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConsoleCommandClient::kName, "run", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ConsoleCommandProvider*>(self)->run(haylen::core::ContractValues::fromC(arguments))); });
    }

    [[nodiscard]] static const HaylenDebugConsoleCommandTable& getTable() noexcept {
        static constexpr HaylenDebugConsoleCommandTable table{.run = &ConsoleCommandProvider::runEntry};
        return table;
    }
};

} // namespace haylen::debug
