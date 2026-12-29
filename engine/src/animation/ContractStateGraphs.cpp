#include "animation/ContractStateGraphs.hpp"

#include <utility>

#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayersClient.hpp"
#include "haylen/animation/StateGraphsClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::animation {

HaylenHandle ContractStateGraphs::createPlayer(core::Engine& engine, HaylenHandle graph, std::shared_ptr<StateGraphPlayer::Target> target, HaylenOwner owner) {
    const HaylenInstance held = engine.getClient<StateGraphsClient>().getInstance(graph);
    std::shared_ptr<const StateGraph> played = static_cast<const StateGraph*>(held.pointer)->shared_from_this();
    const std::shared_ptr<StateGraphPlayer> player = core::ContractError::asInvalidResult([&] { return std::make_shared<StateGraphPlayer>(std::move(played), std::move(target)); });
    return engine.getClient<StateGraphPlayersClient>().fromInstance({.type = engine.getTypes().get<StateGraphPlayer>().getId(), .pointer = player.get()}, owner);
}

} // namespace haylen::animation
