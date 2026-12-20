#pragma once

#include <memory>

#include "haylen/2d/animation/Animator.hpp"
#include "haylen/2d/animation/BatchAnimator2D.hpp"
#include "haylen/2d/animation/Skeleton.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/plugins/LiveObjects.hpp"

namespace haylen::plugins {

// Registers the `spriteAtlas2d` asset type for sprite atlas JSON, whose image shares the texture cache, and the `skeleton2d` asset type for `.skeleton` files, whose atlas shares the atlas cache. It follows the animators, skeletons and batch animators that the app creates, so an app that redraws on change draws while one of them plays.
class Animation2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.animation2d.Animation2D";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    void track(const std::shared_ptr<animation2d::Animator>& animator);
    void track(const std::shared_ptr<animation2d::Skeleton>& skeleton);
    void track(const std::shared_ptr<animation2d::BatchAnimator2D>& batch);

  private:
    // Whether an animator, a skeleton or a batch animator plays, which its next update moves.
    [[nodiscard]] bool isMoving() const;

    struct DecodedAtlas;
    struct DecodedSkeleton;

    LiveObjects<animation2d::Animator> animators;
    LiveObjects<animation2d::Skeleton> skeletons;
    LiveObjects<animation2d::BatchAnimator2D> batches;
};

} // namespace haylen::plugins
