// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `a88ca182da44729eb763e41274a61cd924cd5c291c9383c2e247f4c1bd63d12d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/animation/StateGraphsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation {

// The base of an implementation of `haylen.animation.StateGraphs`, whose object fills the table of the contract with the functions of the class.
class StateGraphsProvider {
  public:
    virtual ~StateGraphsProvider() = default;

    StateGraphsProvider(const StateGraphsProvider&) = delete;
    StateGraphsProvider& operator=(const StateGraphsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StateGraphsClient getClient() noexcept {
        return StateGraphsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StateGraphsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StateGraphsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] StateGraphsClient getInner() const noexcept {
        return StateGraphsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const StateGraphsClient::Options& options) = 0;
    virtual void getStates(HaylenHandle graph, HaylenSink states) = 0;
    virtual void getParameters(HaylenHandle graph, HaylenSink parameters) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle graph) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle graph) = 0;

  protected:
    StateGraphsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimationStateGraphsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION_STATE_GRAPHS_OPTIONS_TYPE, "haylen.animation.StateGraphs.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<StateGraphsProvider*>(self)->getKnownChains(), StateGraphsClient::kName, "create");
            *result = static_cast<StateGraphsProvider*>(self)->create(owner, StateGraphsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getStatesEntry(void* self, HaylenHandle graph, HaylenSink states, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphsClient::kName, "getStates", {}}, [&] { static_cast<StateGraphsProvider*>(self)->getStates(graph, states); });
    }

    static HaylenResult getParametersEntry(void* self, HaylenHandle graph, HaylenSink parameters, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphsClient::kName, "getParameters", {}}, [&] { static_cast<StateGraphsProvider*>(self)->getParameters(graph, parameters); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle graph, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphsClient::kName, "getInstance", {}}, [&] { *result = static_cast<StateGraphsProvider*>(self)->getInstance(graph); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphsClient::kName, "fromInstance", {}}, [&] { *result = static_cast<StateGraphsProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle graph, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphsClient::kName, "release", {}}, [&] { static_cast<StateGraphsProvider*>(self)->release(graph); });
    }

    [[nodiscard]] static const HaylenAnimationStateGraphsTable& getTable() noexcept {
        static constexpr HaylenAnimationStateGraphsTable table{.create = &StateGraphsProvider::createEntry, .getStates = &StateGraphsProvider::getStatesEntry, .getParameters = &StateGraphsProvider::getParametersEntry, .getInstance = &StateGraphsProvider::getInstanceEntry, .fromInstance = &StateGraphsProvider::fromInstanceEntry, .release = &StateGraphsProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation
