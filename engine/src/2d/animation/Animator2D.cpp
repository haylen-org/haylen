#include "haylen/2d/animation/Animator2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/animation/AnimatorComponent2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::animation2d {

Animator2D::Animator2D(nodes::Component animator) : component(std::move(animator)) {
    if (dynamic_cast<const AnimatorComponent2D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("An animator handle needs an \"animator2d\" component.");
    }
}

const std::shared_ptr<const Skeleton2D>& Animator2D::getSkeleton() const {
    return AnimatorComponent2D::find(component).entry.skeleton;
}

void Animator2D::setSkeleton(std::shared_ptr<const Skeleton2D> value) {
    AnimatorComponent2D::find(component).entry.setSkeleton(std::move(value));
}

const std::shared_ptr<Pose2D>& Animator2D::getPose() const {
    return AnimatorComponent2D::find(component).entry.pose;
}

// The drawer asks for the pose of every node it draws, so the walk over the types of the tree allocates nothing.
const Pose2D* Animator2D::findPose(const nodes::Node& node) {
    nodes::ComponentStore& store = node.getTree().getComponents();
    for (std::size_t place = 0; place < store.getColumnCount(); ++place) {
        const nodes::ComponentStore::Column column = store.getColumn(place);
        if (dynamic_cast<const AnimatorComponent2D*>(&column.pool.getType()) == nullptr) {
            continue;
        }

        const std::uint32_t index = node.getIndex() < column.indices.size() ? column.indices[node.getIndex()] : nodes::ComponentStore::kAbsent;
        if (index == nodes::ComponentStore::kAbsent) {
            return nullptr;
        }

        return static_cast<AnimatorComponent2D::Pool&>(column.pool).at(index).pose.get();
    }

    return nullptr;
}

const std::string& Animator2D::getClip() const {
    return AnimatorComponent2D::find(component).entry.clip;
}

void Animator2D::setClip(std::string_view name) {
    if (!name.empty()) {
        requireClip(name);
    }

    AnimatorComponent2D::find(component).entry.setClip(std::string(name));
}

void Animator2D::requireClip(std::string_view name) const {
    const AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    if (!entry.skeleton) {
        throw std::invalid_argument(std::format("The animator of \"{}\" has no skeleton, so it has no clip \"{}\" to play. Give it a skeleton first.", component.getNode().getPath(), name));
    }
    if (!entry.hasClip(name)) {
        throw std::invalid_argument(std::format("The skeleton of the animator of \"{}\" holds no clip named \"{}\".", component.getNode().getPath(), name));
    }
}

bool Animator2D::isPlaying() const {
    return AnimatorComponent2D::find(component).entry.playback.player != nullptr;
}

const Clip2D* Animator2D::getPlayingClip() const {
    const AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    return entry.playback.player ? &entry.playback.player->getClip() : nullptr;
}

float Animator2D::getTime() const {
    return AnimatorComponent2D::find(component).entry.getTime();
}

void Animator2D::setTime(float value) {
    AnimatorComponent2D::find(component).entry.setTime(value);
}

double Animator2D::getElapsed() const {
    const AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    return entry.playback.player ? entry.playback.player->getElapsed() : 0.0;
}

float Animator2D::getSpeed() const {
    return AnimatorComponent2D::find(component).entry.getSpeed();
}

void Animator2D::setSpeed(float value) {
    AnimatorComponent2D::find(component).entry.setSpeed(value);
}

bool Animator2D::isPaused() const {
    return AnimatorComponent2D::find(component).entry.isPaused();
}

void Animator2D::setPaused(bool value) {
    AnimatorComponent2D::find(component).entry.setPaused(value);
}

bool Animator2D::isHolding() const {
    return AnimatorComponent2D::find(component).entry.isHolding();
}

void Animator2D::setHolding(bool value) {
    AnimatorComponent2D::find(component).entry.setHolding(value);
}

animation::Loop Animator2D::getLoop() const {
    return AnimatorComponent2D::find(component).entry.getLoop();
}

void Animator2D::setLoop(animation::Loop value) {
    AnimatorComponent2D::find(component).entry.setLoop(value);
}

bool Animator2D::isFinished() const {
    const AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    return entry.playback.player && entry.playback.player->isFinished();
}

void Animator2D::addLayer(std::string_view name, const Layer& layer) {
    AnimatorComponent2D::find(component).entry.addLayer(name, layer);
}

void Animator2D::removeLayer(std::string_view name) {
    AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    if (entry.blend && std::ranges::find(entry.blend->layers, name) != entry.blend->layers.end()) {
        throw std::invalid_argument(std::format("The blend node \"{}\" of the animator of \"{}\" blends the layer \"{}\". Take the blend away before the layer.", entry.blend->node, entry.node.getPath(), name));
    }

    std::erase_if(entry.layers, [name](const AnimatorComponent2D::Layer& layer) { return layer.name == name; });
}

std::vector<std::string> Animator2D::getLayers() const {
    std::vector<std::string> names;
    for (const AnimatorComponent2D::Layer& layer : AnimatorComponent2D::find(component).entry.layers) {
        names.push_back(layer.name);
    }

    return names;
}

float Animator2D::getLayerWeight(std::string_view name) const {
    return AnimatorComponent2D::find(component).entry.getLayer(name).settings.weight;
}

void Animator2D::fadeSpeed(float speed, float seconds) {
    AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    if (!std::isfinite(speed)) {
        throw std::invalid_argument(std::format("The speed of the animator of \"{}\" is a finite number, while it was given {}.", entry.node.getPath(), speed));
    }
    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument(std::format("The speed of the animator of \"{}\" changes over a finite number of seconds from zero, while it was given {}.", entry.node.getPath(), seconds));
    }
    if (seconds == 0.0F) {
        entry.setSpeed(speed);
        return;
    }

    entry.speedTarget = speed;
    entry.speedRate = std::abs(speed - entry.getSpeed()) / seconds;
}

void Animator2D::fadeLayer(std::string_view name, float weight, float seconds) {
    AnimatorComponent2D::Layer& layer = AnimatorComponent2D::find(component).entry.getLayer(name);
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

void Animator2D::addModifier(std::string_view name, std::shared_ptr<SkeletonModifier2D> modifier, float weight) {
    AnimatorComponent2D::find(component).entry.takeModifiers().add(name, std::move(modifier), weight);
}

void Animator2D::removeModifier(std::string_view name) {
    const AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    if (entry.modifiers) {
        entry.modifiers->remove(name);
    }
}

std::shared_ptr<SkeletonModifier2D> Animator2D::findModifier(std::string_view name) const {
    const AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    return entry.modifiers ? entry.modifiers->find(name) : nullptr;
}

std::vector<std::string> Animator2D::getModifiers() const {
    const AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    return entry.modifiers ? entry.modifiers->getNames() : std::vector<std::string>();
}

float Animator2D::getModifierWeight(std::string_view name) const {
    return AnimatorComponent2D::find(component).entry.takeModifiers().getWeight(name);
}

void Animator2D::fadeModifier(std::string_view name, float weight, float seconds) {
    AnimatorComponent2D::find(component).entry.takeModifiers().fade(name, weight, seconds);
}

const std::optional<Animator2D::Blend>& Animator2D::getBlend() const {
    return AnimatorComponent2D::find(component).entry.blend;
}

void Animator2D::setBlend(std::optional<Blend> value) {
    AnimatorComponent2D::find(component).entry.setBlend(std::move(value));
}

math::Vec2 Animator2D::getBlendParameter() const {
    return AnimatorComponent2D::find(component).entry.blendParameter;
}

void Animator2D::setBlendParameter(math::Vec2 value) {
    AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(component).entry;
    if (!std::isfinite(value.x) || !std::isfinite(value.y)) {
        throw std::invalid_argument(std::format("The blend parameter of the animator of \"{}\" needs finite numbers.", entry.node.getPath()));
    }

    entry.blendParameter = value;
}

void Animator2D::save(State& state) const {
    AnimatorComponent2D::find(component).entry.save(state);
}

void Animator2D::restore(const State& state) {
    AnimatorComponent2D::find(component).entry.restore(state);
}

std::uint64_t Animator2D::computeStateHash() const {
    return AnimatorComponent2D::find(component).entry.computeStateHash();
}

core::Connection Animator2D::onEvent(core::Signal<const animation::Event&>::Slot slot, core::Signal<const animation::Event&>::Options options) {
    return AnimatorComponent2D::find(component).entry.listeners->eventFired.connect(std::move(slot), std::move(options));
}

core::Connection Animator2D::onComplete(core::Signal<const animation::Event&>::Slot slot, core::Signal<const animation::Event&>::Options options) {
    return AnimatorComponent2D::find(component).entry.listeners->completed.connect(std::move(slot), std::move(options));
}

bool Animator2D::StateGraphTarget::hasClip(std::string_view name) const {
    return AnimatorComponent2D::find(animator.getComponent()).entry.hasClip(name);
}

double Animator2D::StateGraphTarget::getTime() const {
    if (layer.empty()) {
        return animator.getTime();
    }

    const AnimatorComponent2D::Layer& played = AnimatorComponent2D::find(animator.getComponent()).entry.getLayer(layer);
    return played.playback.player ? played.playback.player->getTime() : 0.0;
}

double Animator2D::StateGraphTarget::getElapsed() const {
    if (layer.empty()) {
        return animator.getElapsed();
    }

    const AnimatorComponent2D::Layer& played = AnimatorComponent2D::find(animator.getComponent()).entry.getLayer(layer);
    return played.playback.player ? played.playback.player->getElapsed() : 0.0;
}

float Animator2D::StateGraphTarget::getCycleDuration() const {
    if (layer.empty()) {
        const Clip2D* playing = animator.getPlayingClip();
        return playing != nullptr ? playing->duration : 0.0F;
    }

    const AnimatorComponent2D::Layer& played = AnimatorComponent2D::find(animator.getComponent()).entry.getLayer(layer);
    return played.playback.player ? played.playback.player->getClip().duration : 0.0F;
}

// Only the clip of the animator blends trees, so the layers keep their clips.
bool Animator2D::StateGraphTarget::canBlend() const {
    return layer.empty();
}

float Animator2D::StateGraphTarget::getDuration(std::string_view clip) const {
    const std::shared_ptr<const Skeleton2D>& skeleton = animator.getSkeleton();
    const Clip2D* found = skeleton ? skeleton->findClip(clip) : nullptr;
    return found != nullptr ? found->duration : 0.0F;
}

void Animator2D::StateGraphTarget::blend(std::span<const animation::BlendTree::Leaf> leaves, float weight) {
    AnimatorComponent2D::find(animator.getComponent()).entry.blendLeaves(leaves, weight);
}

// The clip of the state before plays on and fades out as the fade of the transition says, while the clip of the new state takes the loop mode of a state.
void Animator2D::StateGraphTarget::play(const std::string& clip, double share, const animation::StateGraph::Fade& fade) {
    animator.requireClip(clip);
    AnimatorComponent2D::Entry& entry = AnimatorComponent2D::find(animator.getComponent()).entry;
    if (layer.empty()) {
        entry.crossFade(clip, fade);
        animator.setLoop(animation::Loop::Loop);
        animator.setTime(static_cast<float>(share * static_cast<double>(getCycleDuration())));
        return;
    }

    AnimatorComponent2D::Layer& played = entry.getLayer(layer);
    played.settings.loop = animation::Loop::Loop;
    entry.crossFadeLayer(played, clip, fade);
    played.playback.player->setTime(static_cast<float>(share * static_cast<double>(getCycleDuration())));
}

} // namespace haylen::animation2d
