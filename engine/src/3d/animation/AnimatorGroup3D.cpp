#include "haylen/3d/animation/AnimatorGroup3D.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::animation3d {

// The settings of the group reach the animator before it joins, so an animator that refuses them stays out of the group, and one that lacks the clip of the group keeps its own settings.
void AnimatorGroup3D::add(Animator3D animator) {
    prune();
    if (!animator.isValid()) {
        throw std::invalid_argument("An animator group takes the handle of an animator whose node still holds it.");
    }
    if (std::ranges::find(animators, animator) != animators.end()) {
        throw std::invalid_argument("The animator is in the group already.");
    }

    if (clip && !holdsClip(animator, *clip)) {
        throw std::invalid_argument("The animator holds no clip named \"" + *clip + "\", which the group plays. Add the clip to the animator first.");
    }

    if (loop) {
        animator.setLoop(*loop);
    }
    if (speed) {
        animator.setSpeed(*speed);
    }
    if (holding) {
        animator.setHolding(*holding);
    }
    if (clip) {
        const auto playing = std::ranges::find_if(animators, [this](const Animator3D& member) { return member.isPlaying() && member.getClip() == *clip; });
        animator.setClip(*clip);
        if (playing != animators.end()) {
            animator.setTime(playing->getTime());
        }
    }
    if (paused) {
        animator.setPaused(*paused);
    }

    animators.push_back(std::move(animator));
}

void AnimatorGroup3D::remove(const Animator3D& animator) {
    std::erase(animators, animator);
}

std::span<const Animator3D> AnimatorGroup3D::getAnimators() {
    prune();
    return animators;
}

void AnimatorGroup3D::setClip(std::string_view name) {
    prune();
    for (const Animator3D& animator : animators) {
        if (!holdsClip(animator, name)) {
            throw std::invalid_argument("An animator of the group holds no clip named \"" + std::string(name) + "\". Add the clip to every animator of the group first.");
        }
    }

    if (clip == name) {
        return;
    }

    // Every animator starts the clip, also one that plays it on its own, so they move in step. A track of a plugin that a clip keys may change the group or end an animator while it tells its rest, so the group walks a copy.
    clip = std::string(name);
    for (Animator3D& animator : std::vector<Animator3D>(animators)) {
        if (animator.isValid()) {
            animator.crossfade(*clip, {});
        }
    }
}

void AnimatorGroup3D::setPaused(bool value) {
    prune();
    for (Animator3D& animator : animators) {
        animator.setPaused(value);
    }
    paused = value;
}

void AnimatorGroup3D::setSpeed(float value) {
    prune();
    checkSpeed(value);
    for (Animator3D& animator : animators) {
        animator.setSpeed(value);
    }
    speed = value;
}

void AnimatorGroup3D::setLoop(animation::Loop value) {
    prune();
    for (Animator3D& animator : animators) {
        animator.setLoop(value);
    }
    loop = value;
}

void AnimatorGroup3D::setHolding(bool value) {
    prune();
    for (Animator3D& animator : animators) {
        animator.setHolding(value);
    }
    holding = value;
}

void AnimatorGroup3D::fadeSpeed(float value, float seconds) {
    prune();
    checkSpeed(value);
    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument("The seconds of a change of speed of an animator group are a finite number from zero.");
    }
    for (Animator3D& animator : animators) {
        animator.fadeSpeed(value, seconds);
    }
    speed = value;
}

std::optional<float> AnimatorGroup3D::getTime() {
    prune();
    if (animators.empty()) {
        return std::nullopt;
    }

    return animators.front().getTime();
}

void AnimatorGroup3D::setTime(float value) {
    prune();
    for (const Animator3D& animator : animators) {
        const std::shared_ptr<const Clip3D> playing = animator.getPlayingClip();
        const float end = playing ? playing->getDuration() : value;
        if (!std::isfinite(value) || value < 0.0F || value > end) {
            throw std::invalid_argument("The time of an animator group must lie within the clip of each of its animators, from zero to its duration.");
        }
    }

    for (Animator3D& animator : animators) {
        animator.setTime(value);
    }
}

bool AnimatorGroup3D::holdsClip(const Animator3D& animator, std::string_view name) {
    return std::ranges::any_of(animator.getClips(), [name](const std::shared_ptr<const Clip3D>& held) { return held->getName() == name; });
}

void AnimatorGroup3D::checkSpeed(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The speed of an animator group is a finite number.");
    }
}

void AnimatorGroup3D::prune() {
    std::erase_if(animators, [](const Animator3D& animator) { return !animator.isValid(); });
}

} // namespace haylen::animation3d
