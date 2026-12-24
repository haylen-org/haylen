#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/PoseBatch3D.hpp"
#include "haylen/3d/animation/ScriptNode3D.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
#include "haylen/3d/animation/TimelinePlayer3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::animation3d {
class AnimatorComponent3D;
class Animators3DService;
class BoneAttachmentComponent3D;
class Clips3DService;
class ScriptNodes3D;
class SkeletonModifiers3DService;
class Skeletons3DService;
class TimelinePlayers3DService;
class Timelines3DService;
} // namespace haylen::animation3d

namespace haylen::animation3d {

// Adds the component types of 3D animation to the registry of the nodes plugin as it starts, after that plugin: the `animator3d`, which plays clips on a pose and on the nodes of its subtree, and the `boneAttachment3d`, which places its node at a bone of the pose of the nearest animator above it, and adds the asset type `timeline3d`, which reads `.timeline` files into a `std::shared_ptr<Timeline3D>` and reloads a changed file through `Timeline3D::replace`. Before the update of the nodes plugin, in the stage `haylen.stage.preUpdate`, it weighs the layers of the animators by their script nodes. Its update, after the update of the nodes plugin, runs the skeleton modifiers of the animators, which may read nodes and run Lua, then the listeners of the events that the animators passed in that phase, and it keeps the kinds of skeleton modifiers by name with the built-in kinds `twoBone`, `ccd`, `fabrik`, `jacobian`, `spline`, `springBones`, `footPlacement`, `trackedHand`, `trackedBody`, `trackedFace`, `lookAt`, `copyTransform`, `convertTransform`, `limitRotation`, `limitAngularVelocity` and `twistDistribution`, to which plugins of any language add theirs through `haylen.animation3d.SkeletonModifiers3D`. Those plugins reach the animators through `haylen.animation3d.Animators3D` make skeletons and clips through `haylen.animation3d.Skeletons3D` and `haylen.animation3d.Clips3D`, and make and play timelines through `haylen.animation3d.Timelines3D` and `haylen.animation3d.TimelinePlayers3D`. It follows the clip players, pose batches and timeline players that the app creates and updates itself, so an app that redraws on change draws while one of them moves, as the nodes plugin does for its animators.
class Animation3DPlugin final : public core::Plugin {
  public:
    Animation3DPlugin();
    ~Animation3DPlugin() override;

    Animation3DPlugin(const Animation3DPlugin&) = delete;
    Animation3DPlugin& operator=(const Animation3DPlugin&) = delete;

    static constexpr std::string_view kService = "haylen.animation3d.Animation3D";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void update(core::Engine& engine, const core::Plugin::StageContext& context);
    void weighScriptNodes(core::Engine& engine, const core::Plugin::StageContext& context);

    // Adds a script node to the target animator under a name, which runs once in every frame before the animators sample their clips, and returns the connection that removes it, which also ends with its owner. Throws `std::invalid_argument` for an empty name, no input, an input that repeats, names no layer of the animator or names an additive layer, and no function, and a frame throws the name of the node for weights that it cannot take.
    core::Connection addScriptNode(const Animator3D& target, std::string name, ScriptNode3D node, core::Lifetime owner = {});
    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    void track(const std::shared_ptr<ClipPlayer3D>& player);
    void track(const std::shared_ptr<PoseBatch3D>& batch);
    void track(const std::shared_ptr<TimelinePlayer3D>& player);

    // The kinds of skeleton modifiers, which plugins and scripts extend.
    [[nodiscard]] SkeletonModifiers3D& getSkeletonModifiers() noexcept {
        return skeletonModifiers;
    }

    // The type of the `animator3d` component, which `Animator3D` handles.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getAnimatorType() const noexcept;
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getBoneAttachmentType() const noexcept;

  private:
    [[nodiscard]] bool isMoving() const;
    void addBuiltInModifiers();
    void addTimelineType(core::Engine& engine);

    HaylenObject animationObject{};
    HaylenObject nodesObject{};
    std::shared_ptr<AnimatorComponent3D> animator;
    std::shared_ptr<BoneAttachmentComponent3D> boneAttachment;
    std::unique_ptr<ScriptNodes3D> scriptNodes;
    core::LiveObjects<ClipPlayer3D> players;
    core::LiveObjects<PoseBatch3D> batches;
    core::LiveObjects<TimelinePlayer3D> timelines;
    SkeletonModifiers3D skeletonModifiers;
    std::unique_ptr<SkeletonModifiers3DService> skeletonModifiersService;
    std::unique_ptr<Animators3DService> animators;
    std::unique_ptr<Skeletons3DService> skeletons;
    std::unique_ptr<Clips3DService> clips;
    std::unique_ptr<Timelines3DService> sequences;
    std::unique_ptr<TimelinePlayers3DService> sequencePlayers;
};

} // namespace haylen::animation3d
