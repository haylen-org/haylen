// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `df95d20ddea24e70435ab9d6e4e1e7f757b5d6548aa6bed512932e1c91ababe6`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/ai/MachineStateClient.hpp"
#include "haylen/ai/StateMachinesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.StateMachines`, whose object fills the table of the contract with the functions of the class.
class StateMachinesProvider {
  public:
    virtual ~StateMachinesProvider() = default;

    StateMachinesProvider(const StateMachinesProvider&) = delete;
    StateMachinesProvider& operator=(const StateMachinesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StateMachinesClient getClient() noexcept {
        return StateMachinesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StateMachinesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StateMachinesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] StateMachinesClient getInner() const noexcept {
        return StateMachinesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const StateMachinesClient::Options& options) = 0;
    virtual void release(HaylenHandle machine) = 0;
    virtual void addState(HaylenHandle machine, std::string_view name, MachineStateClient state) = 0;
    virtual void change(HaylenHandle machine, std::string_view name) = 0;
    virtual void update(HaylenHandle machine, float deltaSeconds) = 0;
    [[nodiscard]] virtual std::string_view getCurrent(HaylenHandle machine) = 0;
    [[nodiscard]] virtual std::string_view getPrevious(HaylenHandle machine) = 0;
    [[nodiscard]] virtual double getElapsed(HaylenHandle machine) = 0;

  protected:
    StateMachinesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAiStateMachinesOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateMachinesClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_AI_STATE_MACHINES_OPTIONS_TYPE, "haylen.ai.StateMachines.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<StateMachinesProvider*>(self)->getKnownChains(), StateMachinesClient::kName, "create");
            *result = static_cast<StateMachinesProvider*>(self)->create(owner, StateMachinesClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle machine, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateMachinesClient::kName, "release", {}}, [&] { static_cast<StateMachinesProvider*>(self)->release(machine); });
    }

    static HaylenResult addStateEntry(void* self, HaylenHandle machine, HaylenString name, HaylenObject state, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateMachinesClient::kName, "addState", {}}, [&] {
            haylen::core::ContractArguments::require(state, StateMachinesClient::kName, "addState", "state");
            static_cast<StateMachinesProvider*>(self)->addState(machine, haylen::core::ContractValues::fromC(name), MachineStateClient(state));
        });
        // clang-format on
    }

    static HaylenResult changeEntry(void* self, HaylenHandle machine, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateMachinesClient::kName, "change", {}}, [&] { static_cast<StateMachinesProvider*>(self)->change(machine, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle machine, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateMachinesClient::kName, "update", {}}, [&] { static_cast<StateMachinesProvider*>(self)->update(machine, deltaSeconds); });
    }

    static HaylenResult getCurrentEntry(void* self, HaylenHandle machine, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateMachinesClient::kName, "getCurrent", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<StateMachinesProvider*>(self)->getCurrent(machine)); });
    }

    static HaylenResult getPreviousEntry(void* self, HaylenHandle machine, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateMachinesClient::kName, "getPrevious", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<StateMachinesProvider*>(self)->getPrevious(machine)); });
    }

    static HaylenResult getElapsedEntry(void* self, HaylenHandle machine, double* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateMachinesClient::kName, "getElapsed", {}}, [&] { *result = static_cast<StateMachinesProvider*>(self)->getElapsed(machine); });
    }

    [[nodiscard]] static const HaylenAiStateMachinesTable& getTable() noexcept {
        static constexpr HaylenAiStateMachinesTable table{.create = &StateMachinesProvider::createEntry, .release = &StateMachinesProvider::releaseEntry, .addState = &StateMachinesProvider::addStateEntry, .change = &StateMachinesProvider::changeEntry, .update = &StateMachinesProvider::updateEntry, .getCurrent = &StateMachinesProvider::getCurrentEntry, .getPrevious = &StateMachinesProvider::getPreviousEntry, .getElapsed = &StateMachinesProvider::getElapsedEntry};
        return table;
    }
};

} // namespace haylen::ai
