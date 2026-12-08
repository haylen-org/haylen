#pragma once

#include <memory>
#include <string_view>

#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/PoseBatch3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/plugins/LiveObjects.hpp"

namespace haylen::animation3d {
class AnimatorComponent3D;
class BoneAttachmentComponent3D;
} // namespace haylen::animation3d

namespace haylen::plugins {

// Adds the component types of 3D animation to the registry of the 3D nodes plugin as it starts, after that plugin: the `animator`, which plays clips on a pose and on the nodes of its subtree, and the `boneAttachment`, which places its node at a bone of the pose of the nearest animator above it. Its update, which follows the update of the 3D nodes plugin, runs the listeners of the events that the animators passed in that phase. It follows the clip players and pose batches that the app creates and updates itself, so an app that redraws on change draws while one of them moves, as the 3D nodes plugin does for its animators.
class Animation3DPlugin final : public core::Plugin {
  public:
    Animation3DPlugin();
    ~Animation3DPlugin() override;

    Animation3DPlugin(const Animation3DPlugin&) = delete;
    Animation3DPlugin& operator=(const Animation3DPlugin&) = delete;

    static constexpr std::string_view kService = "haylen.animation3d.Animation3DPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void update(core::Engine& engine, const core::Plugin::StageContext& context);
    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    void track(const std::shared_ptr<animation3d::ClipPlayer3D>& player);
    void track(const std::shared_ptr<animation3d::PoseBatch3D>& batch);

    // The type of the `animator` component, which `animation3d::Animator3D` handles.
    [[nodiscard]] std::shared_ptr<const nodes3d::ComponentType3D> getAnimatorType() const noexcept;
    [[nodiscard]] std::shared_ptr<const nodes3d::ComponentType3D> getBoneAttachmentType() const noexcept;

  private:
    [[nodiscard]] bool isMoving() const;

    std::shared_ptr<animation3d::AnimatorComponent3D> animator;
    std::shared_ptr<animation3d::BoneAttachmentComponent3D> boneAttachment;
    LiveObjects<animation3d::ClipPlayer3D> players;
    LiveObjects<animation3d::PoseBatch3D> batches;
};

} // namespace haylen::plugins
