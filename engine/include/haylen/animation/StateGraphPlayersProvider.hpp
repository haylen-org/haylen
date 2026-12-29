// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `c1c59c148a8b46822b3fda51c9d1ad36bbc2515f31c7a9896bf35b5a007b6e0c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/StateGraphPlayersClient.hpp"
#include "haylen/animation/StateGraphTargetClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::animation {

// The base of an implementation of `haylen.animation.StateGraphPlayers`, whose object fills the table of the contract with the functions of the class.
class StateGraphPlayersProvider {
  public:
    virtual ~StateGraphPlayersProvider() = default;

    StateGraphPlayersProvider(const StateGraphPlayersProvider&) = delete;
    StateGraphPlayersProvider& operator=(const StateGraphPlayersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StateGraphPlayersClient getClient() noexcept {
        return StateGraphPlayersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StateGraphPlayersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StateGraphPlayersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] StateGraphPlayersClient getInner() const noexcept {
        return StateGraphPlayersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const StateGraphPlayersClient::Options& options) = 0;
    virtual void setParameter(HaylenHandle player, std::string_view name, const haylen::core::Variant& value) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& getParameter(HaylenHandle player, std::string_view name) = 0;
    virtual void trigger(HaylenHandle player, std::string_view name) = 0;
    virtual void update(HaylenHandle player, float deltaSeconds) = 0;
    virtual void enter(HaylenHandle player, std::string_view state) = 0;
    virtual void travel(HaylenHandle player, std::string_view state) = 0;
    [[nodiscard]] virtual StateGraphPlayersClient::State getState(HaylenHandle player) = 0;
    virtual void listen(HaylenHandle player, StateGraphPlayersClient::Event event, HaylenCallback heard, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle player) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle player) = 0;

  protected:
    StateGraphPlayersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimationStateGraphPlayersOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_OPTIONS_TYPE, "haylen.animation.StateGraphPlayers.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<StateGraphPlayersProvider*>(self)->getKnownChains(), StateGraphPlayersClient::kName, "create");
            haylen::core::ContractArguments::require(options->target, StateGraphPlayersClient::kName, "create", "options.target");
            *result = static_cast<StateGraphPlayersProvider*>(self)->create(owner, StateGraphPlayersClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult setParameterEntry(void* self, HaylenHandle player, HaylenString name, HaylenVariant value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "setParameter", {}}, [&] { static_cast<StateGraphPlayersProvider*>(self)->setParameter(player, haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult getParameterEntry(void* self, HaylenHandle player, HaylenString name, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "getParameter", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<StateGraphPlayersProvider*>(self)->getParameter(player, haylen::core::ContractValues::fromC(name))); });
    }

    static HaylenResult triggerEntry(void* self, HaylenHandle player, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "trigger", {}}, [&] { static_cast<StateGraphPlayersProvider*>(self)->trigger(player, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle player, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "update", {}}, [&] { static_cast<StateGraphPlayersProvider*>(self)->update(player, deltaSeconds); });
    }

    static HaylenResult enterEntry(void* self, HaylenHandle player, HaylenString state, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "enter", {}}, [&] { static_cast<StateGraphPlayersProvider*>(self)->enter(player, haylen::core::ContractValues::fromC(state)); });
    }

    static HaylenResult travelEntry(void* self, HaylenHandle player, HaylenString state, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "travel", {}}, [&] { static_cast<StateGraphPlayersProvider*>(self)->travel(player, haylen::core::ContractValues::fromC(state)); });
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle player, HaylenAnimationStateGraphPlayersState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "getState", {}}, [&] { *result = StateGraphPlayersClient::State::toC(static_cast<StateGraphPlayersProvider*>(self)->getState(player)); });
    }

    static HaylenResult listenEntry(void* self, HaylenHandle player, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<StateGraphPlayersProvider*>(self)->listen(player, static_cast<StateGraphPlayersClient::Event>(event), heard, owner);
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle player, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "getInstance", {}}, [&] { *result = static_cast<StateGraphPlayersProvider*>(self)->getInstance(player); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "fromInstance", {}}, [&] { *result = static_cast<StateGraphPlayersProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle player, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StateGraphPlayersClient::kName, "release", {}}, [&] { static_cast<StateGraphPlayersProvider*>(self)->release(player); });
    }

    [[nodiscard]] static const HaylenAnimationStateGraphPlayersTable& getTable() noexcept {
        static constexpr HaylenAnimationStateGraphPlayersTable table{.create = &StateGraphPlayersProvider::createEntry, .setParameter = &StateGraphPlayersProvider::setParameterEntry, .getParameter = &StateGraphPlayersProvider::getParameterEntry, .trigger = &StateGraphPlayersProvider::triggerEntry, .update = &StateGraphPlayersProvider::updateEntry, .enter = &StateGraphPlayersProvider::enterEntry, .travel = &StateGraphPlayersProvider::travelEntry, .getState = &StateGraphPlayersProvider::getStateEntry, .listen = &StateGraphPlayersProvider::listenEntry, .getInstance = &StateGraphPlayersProvider::getInstanceEntry, .fromInstance = &StateGraphPlayersProvider::fromInstanceEntry, .release = &StateGraphPlayersProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation
