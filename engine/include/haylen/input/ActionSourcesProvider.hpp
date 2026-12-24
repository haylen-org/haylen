// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `7b747d7282a4e032e6fd6409b4dc655b435c10bc82abfc8355fecdc4cf1bea61`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/ActionSourceClient.hpp"
#include "haylen/input/ActionSourcesClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.ActionSources`, whose object fills the table of the contract with the functions of the class.
class ActionSourcesProvider {
  public:
    virtual ~ActionSourcesProvider() = default;

    ActionSourcesProvider(const ActionSourcesProvider&) = delete;
    ActionSourcesProvider& operator=(const ActionSourcesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ActionSourcesClient getClient() noexcept {
        return ActionSourcesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ActionSourcesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ActionSourcesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(const ActionSourcesClient::Description& description, ActionSourceClient source, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle source) = 0;

  protected:
    ActionSourcesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, const HaylenInputActionSourcesDescription* description, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionSourcesClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_INPUT_ACTION_SOURCES_DESCRIPTION_TYPE, "haylen.input.ActionSources.Description"}}}, [&] {
            haylen::core::ContractChain::requireKnown(description->header.next, static_cast<ActionSourcesProvider*>(self)->getKnownChains(), ActionSourcesClient::kName, "add");
            haylen::core::ContractArguments::requireWhole<ActionSourceClient>(source, ActionSourcesClient::kName, "add", "source");
            haylen::core::ContractArguments::requireOwner(owner, ActionSourcesClient::kName, "add", "owner");
            *result = static_cast<ActionSourcesProvider*>(self)->add(ActionSourcesClient::Description::fromC(*description), ActionSourceClient(source), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle source, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionSourcesClient::kName, "remove", {}}, [&] { static_cast<ActionSourcesProvider*>(self)->remove(source); });
    }

    [[nodiscard]] static const HaylenInputActionSourcesTable& getTable() noexcept {
        static constexpr HaylenInputActionSourcesTable table{.add = &ActionSourcesProvider::addEntry, .remove = &ActionSourcesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::input
