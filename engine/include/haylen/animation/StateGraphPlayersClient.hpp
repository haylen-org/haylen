// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `a4dd0bbe56e5c58652e4770ffa498b2cf79b4d607a97b5f2c84da4f0f518f584`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/animation/StateGraphTargetClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::animation {

// The client of the service `haylen.animation.StateGraphPlayers`, which calls the table of its provider. The players of state graphs, each of which keeps the values of the parameters and the state of one character and switches the clips of what it plays on. The function `makeStateGraphPlayer` of `haylen.animation2d.Animators2D` and of `haylen.animation3d.Animators3D` makes a player on the animator of a node, that of `haylen.animation2d.SpriteAnimators2D` one on a sprite animator, that of `haylen.graphics2d.AnimatedBatches2D` one on a sprite of a crowd, the function `create` here one on a target that the plugin wrote itself, and a player that a script made joins with `fromInstance`. A player moves only when `update` moves it, once in each update of the game and before its animator, and it never advances the clips, which the animator does. It lives until it is released or its owner ends, and for as long as a script holds it.
class StateGraphPlayersClient final {
  public:
    // What a player reports.
    enum class Event : std::uint32_t {
        StateChanged,
        Update,
    };

    // What a player of a state graph is made of.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphPlayers.Options";

        HaylenHandle graph{};
        StateGraphTargetClient target{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphPlayersOptions toC(const Options& value) noexcept {
            HaylenAnimationStateGraphPlayersOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.graph = value.graph;
            result.target = value.target.getObject();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimationStateGraphPlayersOptions& value) noexcept {
            Options result;
            result.graph = value.graph;
            result.target = StateGraphTargetClient(value.target);
            result.next = value.header.next;
            return result;
        }
    };

    // Where a player stands.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphPlayers.State";

        std::string_view state{};
        double stateTime{};
        std::string_view clip{};
        bool traveling{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphPlayersState toC(const State& value) noexcept {
            HaylenAnimationStateGraphPlayersState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.state = haylen::core::ContractValues::toC(value.state);
            result.stateTime = value.stateTime;
            result.clip = haylen::core::ContractValues::toC(value.clip);
            result.traveling = value.traveling;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenAnimationStateGraphPlayersState& value) noexcept {
            State result;
            result.state = haylen::core::ContractValues::fromC(value.state);
            result.stateTime = value.stateTime;
            result.clip = haylen::core::ContractValues::fromC(value.clip);
            result.traveling = value.traveling;
            result.next = value.header.next;
            return result;
        }
    };

    // What a listener of a player hears.
    struct Moment {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPH_PLAYERS_MOMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphPlayers.Moment";

        StateGraphPlayersClient::Event event{};
        std::string_view from{};
        std::string_view to{};
        float deltaSeconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphPlayersMoment toC(const Moment& value) noexcept {
            HaylenAnimationStateGraphPlayersMoment result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.event = static_cast<std::uint32_t>(value.event);
            result.from = haylen::core::ContractValues::toC(value.from);
            result.to = haylen::core::ContractValues::toC(value.to);
            result.deltaSeconds = value.deltaSeconds;
            return result;
        }
        [[nodiscard]] static Moment fromC(const HaylenAnimationStateGraphPlayersMoment& value) noexcept {
            Moment result;
            result.event = static_cast<StateGraphPlayersClient::Event>(value.event);
            result.from = haylen::core::ContractValues::fromC(value.from);
            result.to = haylen::core::ContractValues::fromC(value.to);
            result.deltaSeconds = value.deltaSeconds;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation.StateGraphPlayers";

    StateGraphPlayersClient() = default;
    explicit StateGraphPlayersClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimationStateGraphPlayersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const StateGraphPlayersClient::Options& options) const {
        const HaylenAnimationStateGraphPlayersOptions optionsValue = StateGraphPlayersClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void setParameter(HaylenHandle player, std::string_view name, const haylen::core::Variant& value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setParameter(self, player, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setParameter");
    }

    [[nodiscard]] haylen::core::Variant getParameter(HaylenHandle player, std::string_view name) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getParameter(self, player, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getParameter");
        return haylen::core::ContractValues::fromC(result);
    }

    void trigger(HaylenHandle player, std::string_view name) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->trigger(self, player, haylen::core::ContractValues::toC(name), failure.getError());
        failure.check(code, kName, "trigger");
    }

    void update(HaylenHandle player, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, player, deltaSeconds, failure.getError());
        failure.check(code, kName, "update");
    }

    void enter(HaylenHandle player, std::string_view state) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->enter(self, player, haylen::core::ContractValues::toC(state), failure.getError());
        failure.check(code, kName, "enter");
    }

    void travel(HaylenHandle player, std::string_view state) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->travel(self, player, haylen::core::ContractValues::toC(state), failure.getError());
        failure.check(code, kName, "travel");
    }

    [[nodiscard]] StateGraphPlayersClient::State getState(HaylenHandle player) const {
        HaylenAnimationStateGraphPlayersState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, player, &result, failure.getError());
        failure.check(code, kName, "getState");
        return StateGraphPlayersClient::State::fromC(result);
    }

    void listen(HaylenHandle player, StateGraphPlayersClient::Event event, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, player, static_cast<std::uint32_t>(event), heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle player) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, player, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle player) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, player, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAnimationStateGraphPlayersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::StateGraphPlayersClient::Event> : EnumTable<haylen::animation::StateGraphPlayersClient::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"stateChanged", Value::StateChanged}, {"update", Value::Update}}};
};

} // namespace haylen::core
