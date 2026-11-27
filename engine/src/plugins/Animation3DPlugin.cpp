#include "haylen/plugins/Animation3DPlugin.hpp"

#include <memory>

#include "3d/animation/AnimatorComponent3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/plugins/Nodes3DPlugin.hpp"

namespace haylen::plugins {

Animation3DPlugin::Animation3DPlugin() : animator(std::make_shared<animation3d::AnimatorComponent3D>()) {}

Animation3DPlugin::~Animation3DPlugin() = default;

void Animation3DPlugin::start(core::Engine& engine) {
    engine.getPlugin<Nodes3DPlugin>().getComponentTypes().add(animator);
}

void Animation3DPlugin::update(core::Engine&, float) {
    animator->deliverEvents();
}

std::shared_ptr<const nodes3d::ComponentType3D> Animation3DPlugin::getAnimatorType() const noexcept {
    return animator;
}

} // namespace haylen::plugins
