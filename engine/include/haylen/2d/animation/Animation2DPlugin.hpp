#pragma once

#include <memory>
#include <string_view>

#include "haylen/2d/animation/BatchAnimator2D.hpp"
#include "haylen/2d/animation/ClipPlayer2D.hpp"
#include "haylen/2d/animation/SkeletonModifiers2D.hpp"
#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::animation2d {

class AnimatorComponent2D;
class Animators2DService;
class SkeletonModifiers2DService;
class Skeletons2DService;
class SpriteAtlases2DService;

// Registers the `spriteAtlas2d` asset type for sprite atlas JSON, whose image shares the texture cache, and the `skeleton2d` asset type for `.skeleton2d` files, whose atlas shares the atlas cache, and lets the asset types of plugins hand out both. As it starts, it adds the `animator2d` component type of 2D nodes to the registry of the nodes plugin when the app has that plugin, which plays the clips of a skeleton on a pose with the tracks and the blend nodes that plugins add to the animation plugin `haylen.animation`, and its update, which follows the update of the nodes plugin, runs the skeleton modifiers of the animators over the poses that the clips wrote and then the listeners of the events that the animators passed in that phase. It follows the sprite animators, clip players and batch animators that the app creates and updates itself, so an app that redraws on change draws while one of them plays, as the nodes plugin does for its animators.
class Animation2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.animation2d.Animation2D";

    Animation2DPlugin();
    ~Animation2DPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void update(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    void track(const std::shared_ptr<SpriteAnimator2D>& animator);
    void track(const std::shared_ptr<ClipPlayer2D>& player);
    void track(const std::shared_ptr<BatchAnimator2D>& batch);

    // The type of the `animator2d` component, which `Animator2D` handles.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getAnimatorType() const noexcept;

    // The kinds of skeleton modifiers, which the plugins and the scripts of the app fill, and through which `animator:addModifier` makes a modifier from a description.
    [[nodiscard]] SkeletonModifiers2D& getSkeletonModifiers() noexcept {
        return skeletonModifiers;
    }

  private:
    // Whether a sprite animator, a clip player or a batch animator plays, which its next update moves.
    [[nodiscard]] bool isMoving() const;

    struct DecodedAtlas;
    struct DecodedSkeleton;

    std::shared_ptr<AnimatorComponent2D> animatorType;
    SkeletonModifiers2D skeletonModifiers;
    std::unique_ptr<SkeletonModifiers2DService> skeletonModifiersService;
    std::unique_ptr<Animators2DService> animators;
    std::unique_ptr<Skeletons2DService> skeletons;
    std::unique_ptr<SpriteAtlases2DService> atlases;
    HaylenObject animationObject{};
    HaylenObject nodesObject{};
    core::LiveObjects<SpriteAnimator2D> spriteAnimators;
    core::LiveObjects<ClipPlayer2D> clipPlayers;
    core::LiveObjects<BatchAnimator2D> batches;
};

} // namespace haylen::animation2d
