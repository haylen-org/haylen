#include "haylen/3d/animation/Animator3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/animation/AnimatorComponent3D.hpp"

namespace haylen::animation3d {

Animator3D::Animator3D(nodes::Component animator) : component(std::move(animator)) {
    if (dynamic_cast<const AnimatorComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("An animator handle needs an \"animator\" component.");
    }
}

void Animator3D::addClip(std::shared_ptr<const Clip3D> clip) {
    if (!clip) {
        throw std::invalid_argument("An animator needs a clip to add.");
    }
    if (clip->getName().empty()) {
        throw std::invalid_argument("A clip that joins an animator needs a name, which the animator plays it by.");
    }

    const AnimatorComponent3D::Target target = AnimatorComponent3D::find(component);
    if (target.animator.findClip(clip->getName())) {
        throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds a clip named \"" + clip->getName() + "\" already.");
    }

    const bool named = clip->getName() == target.animator.clip;
    const std::string name = clip->getName();
    target.animator.clips.push_back(std::move(clip));
    if (named && !target.animator.player) {
        target.animator.start();
    }
    for (AnimatorComponent3D::Layer& layer : target.animator.layers) {
        if (!layer.player && layer.settings.clip == name) {
            target.animator.startLayer(layer);
        }
    }
}

void Animator3D::removeClip(std::string_view name) {
    const AnimatorComponent3D::Target target = AnimatorComponent3D::find(component);
    const auto found = std::ranges::find_if(target.animator.clips, [name](const std::shared_ptr<const Clip3D>& clip) { return clip->getName() == name; });
    if (found == target.animator.clips.end()) {
        return;
    }

    target.animator.clips.erase(found);
    if (target.animator.player && target.animator.player->getClip().getName() == name) {
        target.animator.start();
    }
    for (AnimatorComponent3D::Layer& layer : target.animator.layers) {
        if (layer.player && layer.player->getClip().getName() == name) {
            target.animator.startLayer(layer);
        }
    }
}

const std::vector<std::shared_ptr<const Clip3D>>& Animator3D::getClips() const {
    return AnimatorComponent3D::find(component).animator.clips;
}

const std::string& Animator3D::getClip() const {
    return AnimatorComponent3D::find(component).animator.clip;
}

void Animator3D::setClip(std::string_view name) {
    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    if (!name.empty() && !animator.findClip(name)) {
        throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds no clip named \"" + std::string(name) + "\". Add the clip to the animator first.");
    }

    animator.setClip(std::string(name));
}

bool Animator3D::isPlaying() const {
    return AnimatorComponent3D::find(component).animator.player != nullptr;
}

std::shared_ptr<const Clip3D> Animator3D::getPlayingClip() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.player ? animator.player->getClipPointer() : nullptr;
}

float Animator3D::getTime() const {
    return AnimatorComponent3D::find(component).animator.getTime();
}

float Animator3D::getElapsed() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.player ? animator.player->getElapsed() : 0.0F;
}

void Animator3D::setTime(float value) {
    AnimatorComponent3D::find(component).animator.setTime(value);
}

float Animator3D::getSpeed() const {
    return AnimatorComponent3D::find(component).animator.getSpeed();
}

void Animator3D::setSpeed(float value) {
    AnimatorComponent3D::find(component).animator.setSpeed(value);
}

bool Animator3D::isPaused() const {
    return AnimatorComponent3D::find(component).animator.isPaused();
}

void Animator3D::setPaused(bool value) {
    AnimatorComponent3D::find(component).animator.setPaused(value);
}

animation::Loop Animator3D::getLoop() const {
    return AnimatorComponent3D::find(component).animator.getLoop();
}

void Animator3D::setLoop(animation::Loop value) {
    AnimatorComponent3D::find(component).animator.setLoop(value);
}

bool Animator3D::isFinished() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.player && animator.player->isFinished();
}

std::span<const float> Animator3D::getValues() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.player ? animator.player->getValues() : std::span<const float>();
}

const std::shared_ptr<const Skeleton3D>& Animator3D::getSkeleton() const {
    return AnimatorComponent3D::find(component).animator.skeleton;
}

void Animator3D::setSkeleton(std::shared_ptr<const Skeleton3D> value) {
    AnimatorComponent3D::find(component).animator.setSkeleton(std::move(value));
}

const Pose3D* Animator3D::getPose() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.pose ? &*animator.pose : nullptr;
}

void Animator3D::addLayer(std::string_view name, const Layer& layer) {
    const AnimatorComponent3D::Target target = AnimatorComponent3D::find(component);
    target.animator.addLayer(name, layer);
}

void Animator3D::removeLayer(std::string_view name) {
    std::erase_if(AnimatorComponent3D::find(component).animator.layers, [name](const AnimatorComponent3D::Layer& layer) { return layer.name == name; });
}

std::vector<std::string> Animator3D::getLayers() const {
    std::vector<std::string> names;
    for (const AnimatorComponent3D::Layer& layer : AnimatorComponent3D::find(component).animator.layers) {
        names.push_back(layer.name);
    }

    return names;
}

float Animator3D::getLayerWeight(std::string_view name) const {
    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.getLayer(name).settings.weight;
}

void Animator3D::fadeLayer(std::string_view name, float weight, float seconds) {
    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    AnimatorComponent3D::Layer& layer = animator.getLayer(name);
    if (!(weight >= 0.0F && weight <= 1.0F)) {
        throw std::invalid_argument(std::format("The weight of the layer \"{}\" must be from 0 to 1, while it was given {}.", name, weight));
    }
    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument(std::format("The layer \"{}\" fades over a finite number of seconds from zero, while it was given {}.", name, seconds));
    }

    layer.target = weight;
    if (seconds == 0.0F) {
        layer.settings.weight = weight;
        layer.rate = 0.0F;
        return;
    }

    layer.rate = std::abs(weight - layer.settings.weight) / seconds;
}

core::Connection Animator3D::onEvent(core::Signal<const animation::Event&>::Slot slot, core::Signal<const animation::Event&>::Options options) {
    return AnimatorComponent3D::find(component).animator.listeners->eventFired.connect(std::move(slot), std::move(options));
}

core::Connection Animator3D::onComplete(core::Signal<const animation::Event&>::Slot slot, core::Signal<const animation::Event&>::Options options) {
    return AnimatorComponent3D::find(component).animator.listeners->completed.connect(std::move(slot), std::move(options));
}

bool Animator3D::StateGraphTarget::hasClip(std::string_view name) const {
    return std::ranges::any_of(animator.getClips(), [name](const std::shared_ptr<const Clip3D>& clip) { return clip->getName() == name; });
}

float Animator3D::StateGraphTarget::getTime() const {
    return animator.getTime();
}

float Animator3D::StateGraphTarget::getElapsed() const {
    return animator.getElapsed();
}

float Animator3D::StateGraphTarget::getCycleDuration() const {
    const std::shared_ptr<const Clip3D> playing = animator.getPlayingClip();
    return playing ? playing->getDuration() : 0.0F;
}

void Animator3D::StateGraphTarget::play(const std::string& clip, float share, float) {
    animator.setLoop(animation::Loop::Loop);
    animator.setClip(clip);
    animator.setTime(share * getCycleDuration());
}

} // namespace haylen::animation3d
