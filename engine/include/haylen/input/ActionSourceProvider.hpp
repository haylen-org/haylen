// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `758c29ef634d82d32e4e04fb818c1ef686faa25333a98efa1db8d47b7c9501c7`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/ActionSourceClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.ActionSource`, whose object fills the table of the contract with the functions of the class.
class ActionSourceProvider {
  public:
    virtual ~ActionSourceProvider() = default;

    ActionSourceProvider(const ActionSourceProvider&) = delete;
    ActionSourceProvider& operator=(const ActionSourceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ActionSourceClient getClient() noexcept {
        return ActionSourceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ActionSourceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ActionSourceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ActionSourceClient::Reading read() = 0;

  protected:
    ActionSourceProvider() = default;

  private:
    static HaylenResult readEntry(void* self, HaylenInputActionSourceReading* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionSourceClient::kName, "read", {}}, [&] { *result = ActionSourceClient::Reading::toC(static_cast<ActionSourceProvider*>(self)->read()); });
    }

    [[nodiscard]] static const HaylenInputActionSourceTable& getTable() noexcept {
        static constexpr HaylenInputActionSourceTable table{.read = &ActionSourceProvider::readEntry};
        return table;
    }
};

} // namespace haylen::input
