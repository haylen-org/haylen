#pragma once

#include <string_view>

#include "core/SharedEntries.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/animation/StateGraphPlayersClient.hpp"
#include "haylen/animation/StateGraphPlayersProvider.hpp"
#include "haylen/animation/StateGraphTargetClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Variant.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::animation {

// The provider of `haylen.animation.StateGraphPlayers`, which moves the players that the animators of both dimensions make for plugins, those of the characters that plugins animate by themselves and those that scripts hand over, and keeps them by their handles until they are released or their owners end. A listener of a player may release it, so each call that moves one holds it.
class StateGraphPlayersService final : public StateGraphPlayersProvider {
  public:
    // Takes the engine, whose kernel holds the owners of the handles and of the listeners, once the plugin starts.
    void start(core::Engine& owner) noexcept;
    void stop();

    [[nodiscard]] HaylenHandle makePlayer(HaylenHandle graph, StateGraphTargetClient target, HaylenOwner owner) override;
    void setParameter(HaylenHandle player, std::string_view name, const core::Variant& value) override;
    [[nodiscard]] const core::Variant& getParameter(HaylenHandle player, std::string_view name) override;
    void trigger(HaylenHandle player, std::string_view name) override;
    void update(HaylenHandle player, float deltaSeconds) override;
    void enter(HaylenHandle player, std::string_view state) override;
    void travel(HaylenHandle player, std::string_view state) override;
    [[nodiscard]] StateGraphPlayersClient::State getState(HaylenHandle player) override;
    void listen(HaylenHandle player, StateGraphPlayersClient::Event event, HaylenCallback heard, HaylenOwner owner) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle player) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle player) override;

  private:
    // Returns the kind of a parameter of the graph of a player. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a name that the graph lacks.
    [[nodiscard]] static StateGraph::Kind findKind(const StateGraphPlayer& player, std::string_view name);

    core::Engine* engine = nullptr;
    core::SharedEntries<StateGraphPlayer> players{"state graph player"};

    // The value that the last read of a parameter handed out, which its caller copies.
    core::Variant answer;
};

} // namespace haylen::animation
