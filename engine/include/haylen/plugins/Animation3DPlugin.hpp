#pragma once

#include <memory>
#include <string_view>

#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/plugins/Plugin.hpp"

namespace haylen::animation3d {
class AnimatorComponent3D;
class BoneAttachmentComponent3D;
} // namespace haylen::animation3d

namespace haylen::plugins {

// Adds the component types of 3D animation to the registry of the 3D nodes plugin as it starts, after that plugin: the `animator`, which plays clips on a pose and on the nodes of its subtree, and the `boneAttachment`, which places its node at a bone of the pose of the nearest animator above it. Its update, which follows the update of the 3D nodes plugin, runs the listeners of the events that the animators passed in that phase.
class Animation3DPlugin final : public Plugin {
  public:
    Animation3DPlugin();
    ~Animation3DPlugin() override;

    Animation3DPlugin(const Animation3DPlugin&) = delete;
    Animation3DPlugin& operator=(const Animation3DPlugin&) = delete;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "animation3d";
    }
    void start(core::Engine& engine) override;
    void update(core::Engine& engine, float deltaSeconds) override;

    // The type of the `animator` component, which `animation3d::Animator3D` handles.
    [[nodiscard]] std::shared_ptr<const nodes3d::ComponentType3D> getAnimatorType() const noexcept;
    [[nodiscard]] std::shared_ptr<const nodes3d::ComponentType3D> getBoneAttachmentType() const noexcept;

  private:
    std::shared_ptr<animation3d::AnimatorComponent3D> animator;
    std::shared_ptr<animation3d::BoneAttachmentComponent3D> boneAttachment;
};

} // namespace haylen::plugins
