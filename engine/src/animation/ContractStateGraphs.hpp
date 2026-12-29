#pragma once

#include <memory>

#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::animation {

// Makes the players of the state graphs of plugins for the animators of both dimensions, whose services name the target of a player.
class ContractStateGraphs final {
  public:
    // Makes a player of the graph of a handle of `haylen.animation.StateGraphs` on a target, and returns its handle of `haylen.animation.StateGraphPlayers` under the owner. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a graph that was released and with `HAYLEN_RESULT_INVALID` for one that the target cannot play.
    [[nodiscard]] static HaylenHandle createPlayer(core::Engine& engine, HaylenHandle graph, std::shared_ptr<StateGraphPlayer::Target> target, HaylenOwner owner);
};

} // namespace haylen::animation
