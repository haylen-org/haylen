#include "animation/StateGraphPlayersService.hpp"

#include <format>
#include <memory>
#include <utility>

#include "animation/ContractStateGraphTarget.hpp"
#include "animation/ContractStateGraphs.hpp"
#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::animation {

void StateGraphPlayersService::start(core::Engine& owner) noexcept {
    engine = &owner;
    players.start(owner);
}

void StateGraphPlayersService::stop() {
    players.stop();
}

HaylenHandle StateGraphPlayersService::makePlayer(HaylenHandle graph, StateGraphTargetClient target, HaylenOwner owner) {
    if (!target.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A state graph player needs a target that plays the clips of its states.");
    }

    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    return ContractStateGraphs::makePlayer(*engine, graph, std::make_shared<ContractStateGraphTarget>(target, lifetime), owner);
}

StateGraph::Kind StateGraphPlayersService::findKind(const StateGraphPlayer& player, std::string_view name) {
    const StateGraph::Parameter* parameter = player.getGraph().findParameter(name);
    if (parameter == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The state graph has no parameter \"{}\".", name));
    }

    return parameter->kind;
}

void StateGraphPlayersService::setParameter(HaylenHandle player, std::string_view name, const core::Variant& value) {
    const std::shared_ptr<StateGraphPlayer> played = players.get(player);
    const StateGraph::Kind kind = findKind(*played, name);
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        switch (kind) {
        case StateGraph::Kind::Number:
            played->setNumber(name, static_cast<float>(value.getNumber()));
            break;
        case StateGraph::Kind::Boolean:
            played->setBoolean(name, value.getBool());
            break;
        case StateGraph::Kind::Trigger:
            if (value.getBool()) {
                played->trigger(name);
            }

            break;
        case StateGraph::Kind::Vector:
            played->setVector(name, value.getVec2());
            break;
        }
    });
    // clang-format on
}

const core::Variant& StateGraphPlayersService::getParameter(HaylenHandle player, std::string_view name) {
    const std::shared_ptr<const StateGraphPlayer> played = players.get(player);
    switch (findKind(*played, name)) {
    case StateGraph::Kind::Number:
        answer = core::Variant::fromNumber(played->getNumber(name));
        break;
    case StateGraph::Kind::Boolean:
        answer = core::Variant::fromBool(played->getBoolean(name));
        break;
    case StateGraph::Kind::Vector:
        answer = core::Variant::fromVec2(played->getVector(name));
        break;
    case StateGraph::Kind::Trigger:
        answer = core::Variant::fromBool(false);
        break;
    }

    return answer;
}

void StateGraphPlayersService::trigger(HaylenHandle player, std::string_view name) {
    const std::shared_ptr<StateGraphPlayer> played = players.get(player);
    core::ContractError::asInvalidResult([&] { played->trigger(name); });
}

void StateGraphPlayersService::update(HaylenHandle player, float deltaSeconds) {
    const std::shared_ptr<StateGraphPlayer> played = players.get(player);
    played->update(deltaSeconds);
}

// The state is found first, so a failure of a listener of the change stays a failure of its own.
void StateGraphPlayersService::enter(HaylenHandle player, std::string_view state) {
    const std::shared_ptr<StateGraphPlayer> played = players.get(player);
    if (!played->getGraph().findState(state)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The state graph has no state \"{}\".", state));
    }

    played->enter(state);
}

void StateGraphPlayersService::travel(HaylenHandle player, std::string_view state) {
    const std::shared_ptr<StateGraphPlayer> played = players.get(player);
    core::ContractError::asInvalidResult([&] { played->travel(state); });
}

StateGraphPlayersClient::State StateGraphPlayersService::getState(HaylenHandle player) {
    const std::shared_ptr<const StateGraphPlayer> played = players.get(player);
    return {.state = played->getState(), .stateTime = played->getStateTime(), .clip = played->getClip(), .traveling = played->isTraveling()};
}

void StateGraphPlayersService::listen(HaylenHandle player, StateGraphPlayersClient::Event event, HaylenCallback heard, HaylenOwner owner) {
    using Client = StateGraphPlayersClient;
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of a state graph player needs a callback.");
    }

    const Client::Event kind = core::ContractEnums::check(event, "event of a state graph player");
    const std::shared_ptr<StateGraphPlayer> played = players.get(player);
    core::LifetimesService& lifetimes = engine->getKernel().getLifetimes();
    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    const std::shared_ptr<core::ContractCallback> held = lifetimes.releaseOnEnd(owner, std::move(callback));
    // clang-format off
    if (kind == Client::Event::Update) {
        static_cast<void>(played->updating.connect([held](float seconds) {
            held->invoke(Client::Moment::toC({.event = Client::Event::Update, .deltaSeconds = seconds}).header);
        }, {.owner = lifetime}));
        return;
    }

    static_cast<void>(played->stateChanged.connect([held](std::string_view from, std::string_view to) {
        held->invoke(Client::Moment::toC({.event = Client::Event::StateChanged, .from = from, .to = to}).header);
    }, {.owner = lifetime}));
    // clang-format on
}

HaylenInstance StateGraphPlayersService::getInstance(HaylenHandle player) {
    return players.getInstance(player);
}

HaylenHandle StateGraphPlayersService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return players.fromInstance(instance, owner);
}

void StateGraphPlayersService::release(HaylenHandle player) {
    players.release(player);
}

} // namespace haylen::animation
