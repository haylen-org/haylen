#include "haylen/3d/animation/Animator3D.hpp"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/animation/AnimatorComponent3D.hpp"

namespace haylen::animation3d {

Animator3D::Animator3D(nodes3d::Component3D animator) : component(std::move(animator)) {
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
    if (AnimatorComponent3D::Pool::findClip(target.animator, clip->getName())) {
        throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds a clip named \"" + clip->getName() + "\" already.");
    }

    const bool named = clip->getName() == target.animator.clip;
    target.animator.clips.push_back(std::move(clip));
    if (named && !target.animator.player) {
        target.pool.start(target.animator);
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
        target.pool.start(target.animator);
    }
}

const std::vector<std::shared_ptr<const Clip3D>>& Animator3D::getClips() const {
    return AnimatorComponent3D::find(component).animator.clips;
}

const std::string& Animator3D::getClip() const {
    return AnimatorComponent3D::find(component).animator.clip;
}

void Animator3D::setClip(std::string_view name) {
    const AnimatorComponent3D::Target target = AnimatorComponent3D::find(component);
    target.pool.setClip(target.animator, name);
}

bool Animator3D::isPlaying() const {
    return AnimatorComponent3D::find(component).animator.player != nullptr;
}

std::shared_ptr<const Clip3D> Animator3D::getPlayingClip() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.player ? animator.player->getClipPointer() : nullptr;
}

float Animator3D::getTime() const {
    return component.get("time").get<float>();
}

void Animator3D::setTime(float value) {
    AnimatorComponent3D::Pool::setTime(AnimatorComponent3D::find(component).animator, value);
}

float Animator3D::getSpeed() const {
    return component.get("speed").get<float>();
}

void Animator3D::setSpeed(float value) {
    AnimatorComponent3D::Pool::setSpeed(AnimatorComponent3D::find(component).animator, value);
}

bool Animator3D::isPaused() const {
    return component.get("paused").get<bool>();
}

void Animator3D::setPaused(bool value) {
    AnimatorComponent3D::Pool::setPaused(AnimatorComponent3D::find(component).animator, value);
}

ClipPlayer3D::Loop Animator3D::getLoop() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.player ? animator.player->getLoop() : animator.options.loop;
}

void Animator3D::setLoop(ClipPlayer3D::Loop value) {
    AnimatorComponent3D::Pool::setLoop(AnimatorComponent3D::find(component).animator, value);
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
    AnimatorComponent3D::Pool::setSkeleton(AnimatorComponent3D::find(component).animator, std::move(value));
}

const Pose3D* Animator3D::getPose() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.pose ? &*animator.pose : nullptr;
}

core::Connection Animator3D::onEvent(core::Signal<const Clip3D::Event&>::Slot slot, core::Signal<const Clip3D::Event&>::Options options) {
    return AnimatorComponent3D::find(component).animator.listeners->eventFired.connect(std::move(slot), std::move(options));
}

core::Connection Animator3D::onComplete(core::Signal<>::Slot slot, core::Signal<>::Options options) {
    return AnimatorComponent3D::find(component).animator.listeners->completed.connect(std::move(slot), std::move(options));
}

} // namespace haylen::animation3d
