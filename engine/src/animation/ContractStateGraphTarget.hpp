#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/animation/StateGraphTargetClient.hpp"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/Lifetime.hpp"

namespace haylen::animation {

// A character that a plugin animates by itself, which the players of `StateGraphPlayers.makePlayer` play on until the owner of the target ends.
class ContractStateGraphTarget final : public StateGraphPlayer::Target {
  public:
    ContractStateGraphTarget(StateGraphTargetClient target, core::Lifetime owner);

    // Each throws the failure of the plugin, and `core::ContractError` with `HAYLEN_RESULT_STALE` once the owner of the target ended.
    [[nodiscard]] bool hasClip(std::string_view name) const override;
    [[nodiscard]] bool canBlend() const override;
    [[nodiscard]] float getDuration(std::string_view clip) const override;
    [[nodiscard]] double getTime() const override;
    [[nodiscard]] double getElapsed() const override;
    [[nodiscard]] float getCycleDuration() const override;
    void play(const std::string& clip, double share, const StateGraph::Fade& fade) override;
    void blend(std::span<const BlendTree::Leaf> leaves, float weight) override;

  private:
    // Returns the plugin while the owner of the target lives.
    [[nodiscard]] const StateGraphTargetClient& getClient() const;

    StateGraphTargetClient client;
    core::Lifetime lifetime;

    // The masks and the clips of an update in the form of the contract, whose room the next update reuses.
    std::vector<HaylenAnimationBoneWeight> weights;
    std::vector<HaylenAnimationStateGraphTargetLeaf> given;
};

} // namespace haylen::animation
