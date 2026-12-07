#pragma once

#include <memory>

#include "haylen/2d/animation/AnimatedBatch.hpp"
#include "haylen/2d/animation/Animator.hpp"
#include "haylen/2d/animation/Skeleton.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/plugins/LiveObjects.hpp"

namespace haylen::plugins {

// Registers the `atlas` asset type for sprite atlas JSON, whose image shares the texture cache, and the `skeleton` asset type for `.skeleton` files, whose atlas shares the atlas cache. It follows the animators, skeletons and animated batches that the app creates, so an app that redraws on change draws while one of them plays.
class Animation2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.animation2d.Animation2DPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Whether an animator, a skeleton or an animated batch plays, which its next update moves.
    [[nodiscard]] bool isAnimating() const override;

    void track(const std::shared_ptr<animation2d::Animator>& animator);
    void track(const std::shared_ptr<animation2d::Skeleton>& skeleton);
    void track(const std::shared_ptr<animation2d::AnimatedBatch>& batch);

  private:
    struct DecodedAtlas;
    struct DecodedSkeleton;

    LiveObjects<animation2d::Animator> animators;
    LiveObjects<animation2d::Skeleton> skeletons;
    LiveObjects<animation2d::AnimatedBatch> batches;
};

} // namespace haylen::plugins
