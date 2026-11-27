#include "haylen/plugins/Animation3DPlugin.hpp"

#include <memory>

#include "3d/animation/AnimatorComponent3D.hpp"
#include "3d/animation/BoneAttachmentComponent3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/plugins/Nodes3DPlugin.hpp"

namespace haylen::plugins {

Animation3DPlugin::Animation3DPlugin() : animator(std::make_shared<animation3d::AnimatorComponent3D>()), boneAttachment(std::make_shared<animation3d::BoneAttachmentComponent3D>(animator)) {}

Animation3DPlugin::~Animation3DPlugin() = default;

void Animation3DPlugin::start(core::Engine& engine) {
    nodes3d::ComponentRegistry3D& types = engine.getPlugin<Nodes3DPlugin>().getComponentTypes();
    types.add(animator);
    types.add(boneAttachment);
}

void Animation3DPlugin::update(core::Engine&, float) {
    animator->deliverEvents();
}

std::shared_ptr<const nodes3d::ComponentType3D> Animation3DPlugin::getAnimatorType() const noexcept {
    return animator;
}

std::shared_ptr<const nodes3d::ComponentType3D> Animation3DPlugin::getBoneAttachmentType() const noexcept {
    return boneAttachment;
}

} // namespace haylen::plugins
