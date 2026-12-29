#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/animation/AnimatorComponent3D.hpp"
#include "haylen/core/Fnv1a.hpp"

namespace haylen::animation3d {

Animator3D::Animator3D(nodes::Component animator) : component(std::move(animator)) {
    if (dynamic_cast<const AnimatorComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("An animator handle needs an \"animator3d\" component.");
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

    target.animator.checkTracks(*clip);
    const bool starts = clip->getName() == target.animator.clip && !target.animator.player;
    if (starts) {
        target.animator.checkProperties(*clip);
        requireTime(*clip, target.animator.options.time);
    }

    const std::string name = clip->getName();
    target.animator.clips.push_back(std::move(clip));
    for (AnimatorComponent3D::Layer& layer : target.animator.layers) {
        if (!layer.player && layer.settings.clip == name) {
            target.animator.startLayer(layer);
        }
    }

    // A track of a plugin that the clip keys may end the animator while it tells its rest, so the clip starts last.
    if (starts) {
        target.animator.start();
    }
}

void Animator3D::removeClip(std::string_view name) {
    const AnimatorComponent3D::Target target = AnimatorComponent3D::find(component);
    const auto found = std::ranges::find_if(target.animator.clips, [name](const std::shared_ptr<const Clip3D>& clip) { return clip->getName() == name; });
    if (found == target.animator.clips.end()) {
        return;
    }

    // The name may be the one that the clip itself holds, which lives as long as the clip.
    const std::shared_ptr<const Clip3D> removed = *found;
    target.animator.clips.erase(found);
    if (target.animator.player && target.animator.player->getClip().getName() == name) {
        target.animator.start();
    }
    for (AnimatorComponent3D::Layer& layer : target.animator.layers) {
        if (layer.player && layer.player->getClip().getName() == name) {
            target.animator.startLayer(layer);
        }
    }

    // A blend tree plays its clips by their names, so the next clip of the name takes the place of this one there too.
    target.animator.dropTreeLeaves(*removed);
}

const std::vector<std::shared_ptr<const Clip3D>>& Animator3D::getClips() const {
    return AnimatorComponent3D::find(component).animator.clips;
}

const std::string& Animator3D::getClip() const {
    return AnimatorComponent3D::find(component).animator.clip;
}

void Animator3D::setClip(std::string_view name) {
    if (!name.empty()) {
        requireClip(name);
    }

    AnimatorComponent3D::find(component).animator.setClip(std::string(name));
}

void Animator3D::requireClip(std::string_view name) const {
    if (!AnimatorComponent3D::find(component).animator.findClip(name)) {
        throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds no clip named \"" + std::string(name) + "\". Add the clip to the animator first.");
    }
}

void Animator3D::requireTime(const Clip3D& clip, const std::optional<float>& time) {
    if (time && !(*time >= 0.0F && *time <= clip.getDuration())) {
        throw std::invalid_argument(std::format("The time {} lies outside the clip \"{}\", which lasts {} seconds.", *time, clip.getName(), clip.getDuration()));
    }
}

void Animator3D::crossfade(std::string_view clip, const Crossfade& with) {
    requireClip(clip);
    if (!std::isfinite(with.seconds) || with.seconds < 0.0F) {
        throw std::invalid_argument(std::format("A crossfade lasts a finite number of seconds from zero, while it was given {}.", with.seconds));
    }
    if (!(with.elapsed >= 0.0F && with.elapsed <= with.seconds)) {
        throw std::invalid_argument(std::format("The seconds of a crossfade that passed already must be from 0 to its {} seconds, while it was given {}.", with.seconds, with.elapsed));
    }

    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    requireTime(*animator.findClip(clip), with.time);
    if (!with.from.empty()) {
        requireClip(with.from);
        requireTime(*animator.findClip(with.from), with.fromTime);
    } else if (animator.player) {
        requireTime(animator.player->getClip(), with.fromTime);
    }

    static_cast<void>(animator.crossfade(clip, with));
}

bool Animator3D::isCrossfading() const {
    return !AnimatorComponent3D::find(component).animator.leaving.isEmpty();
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

double Animator3D::getElapsed() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    return animator.player ? animator.player->getElapsed() : 0.0;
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

bool Animator3D::isHolding() const {
    return AnimatorComponent3D::find(component).animator.isHolding();
}

void Animator3D::setHolding(bool value) {
    AnimatorComponent3D::find(component).animator.setHolding(value);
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

std::span<const float> Animator3D::getMorphWeights(const nodes3d::Node3D& target) const {
    const AnimatorComponent3D::MorphWeights* found = AnimatorComponent3D::find(component).animator.findMorphWeights(target);
    return found != nullptr ? std::span<const float>(found->weights) : std::span<const float>();
}

void Animator3D::addLayer(std::string_view name, const Layer& layer) {
    const AnimatorComponent3D::Target target = AnimatorComponent3D::find(component);
    target.animator.addLayer(name, layer);
}

void Animator3D::removeLayer(std::string_view name) {
    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    if (animator.blend && std::ranges::find(animator.blend->layers, name) != animator.blend->layers.end()) {
        throw std::invalid_argument(std::format("The blend node \"{}\" of the animator of \"{}\" blends the layer \"{}\". Take the blend away before the layer.", animator.blend->node, animator.node.getPath(), name));
    }

    std::erase_if(animator.layers, [name](const AnimatorComponent3D::Layer& layer) { return layer.name == name; });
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

void Animator3D::addModifier(std::string_view name, std::shared_ptr<SkeletonModifier3D> modifier, float weight) {
    AnimatorComponent3D::find(component).animator.addModifier(name, std::move(modifier), weight);
}

// The last modifier that leaves gives the pose back as the clips wrote it, since no update moves a pose that no clip plays. The pose that the modifiers move stays, since a modifier may take itself out while it moves that pose.
void Animator3D::removeModifier(std::string_view name) {
    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    if (!animator.modifiers) {
        return;
    }

    AnimatorComponent3D::Modifiers& modifiers = *animator.modifiers;
    const auto found = std::ranges::find(modifiers.entries, name, &AnimatorComponent3D::Modifier::name);
    if (found == modifiers.entries.end()) {
        return;
    }

    found->modifier->holder.reset();
    modifiers.entries.erase(found);
    if (modifiers.entries.empty()) {
        AnimatorComponent3D::restoreClipped(modifiers);
        modifiers.clipped.clear();
    }
}

std::shared_ptr<SkeletonModifier3D> Animator3D::findModifier(std::string_view name) const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    if (!animator.modifiers) {
        return nullptr;
    }

    const auto found = std::ranges::find(animator.modifiers->entries, name, &AnimatorComponent3D::Modifier::name);
    return found != animator.modifiers->entries.end() ? found->modifier : nullptr;
}

std::vector<std::string> Animator3D::getModifiers() const {
    std::vector<std::string> names;
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    if (animator.modifiers) {
        for (const AnimatorComponent3D::Modifier& entry : animator.modifiers->entries) {
            names.push_back(entry.name);
        }
    }

    return names;
}

float Animator3D::getModifierWeight(std::string_view name) const {
    return AnimatorComponent3D::find(component).animator.getModifier(name).weight;
}

void Animator3D::fadeModifier(std::string_view name, float weight, float seconds) {
    AnimatorComponent3D::Modifier& entry = AnimatorComponent3D::find(component).animator.getModifier(name);
    if (!(weight >= 0.0F && weight <= 1.0F)) {
        throw std::invalid_argument(std::format("The weight of the skeleton modifier \"{}\" must be from 0 to 1, while it was given {}.", name, weight));
    }
    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument(std::format("The skeleton modifier \"{}\" fades over a finite number of seconds from zero, while it was given {}.", name, seconds));
    }

    entry.target = weight;
    if (seconds == 0.0F) {
        entry.weight = weight;
        entry.rate = 0.0F;
        return;
    }

    entry.rate = std::abs(weight - entry.weight) / seconds;
}

void Animator3D::fadeSpeed(float speed, float seconds) {
    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    if (!std::isfinite(speed)) {
        throw std::invalid_argument(std::format("The speed of the animator of \"{}\" is a finite number, while it was given {}.", animator.node.getPath(), speed));
    }
    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument(std::format("The speed of the animator of \"{}\" changes over a finite number of seconds from zero, while it was given {}.", animator.node.getPath(), seconds));
    }
    if (seconds == 0.0F) {
        animator.setSpeed(speed);
        return;
    }

    animator.speedTarget = speed;
    animator.speedRate = std::abs(speed - animator.getSpeed()) / seconds;
}

const std::optional<Animator3D::Blend>& Animator3D::getBlend() const {
    return AnimatorComponent3D::find(component).animator.blend;
}

void Animator3D::setBlend(std::optional<Blend> value) {
    AnimatorComponent3D::find(component).animator.setBlend(std::move(value));
}

const std::optional<Animator3D::RootMotion>& Animator3D::getRootMotion() const {
    return AnimatorComponent3D::find(component).animator.rootMotion;
}

void Animator3D::setRootMotion(std::optional<RootMotion> value) {
    AnimatorComponent3D::find(component).animator.setRootMotion(std::move(value));
}

Animator3D::RootDelta Animator3D::getRootDelta() const {
    return AnimatorComponent3D::find(component).animator.rootDelta;
}

math::Vec2 Animator3D::getBlendParameter() const {
    return AnimatorComponent3D::find(component).animator.blendParameter;
}

void Animator3D::setBlendParameter(math::Vec2 value) {
    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    if (!std::isfinite(value.x) || !std::isfinite(value.y)) {
        throw std::invalid_argument(std::format("The blend parameter of the animator of \"{}\" needs finite numbers.", animator.node.getPath()));
    }

    animator.blendParameter = value;
}

void Animator3D::save(State& state) const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    state.clip = animator.clip;
    state.options = animator.options;
    state.holding = animator.holding;
    state.player = animator.player ? std::optional(animator.player->save()) : std::nullopt;
    state.speedTarget = animator.speedTarget;
    state.speedRate = animator.speedRate;

    const std::vector<AnimatorComponent3D::LeavingClip>& leaving = animator.leaving.getClips();
    state.leaving.resize(leaving.size());
    for (std::size_t index = 0; index < leaving.size(); ++index) {
        state.leaving[index].clip = leaving[index].player->getClip().getName();
        state.leaving[index].player = leaving[index].player->save();
        state.leaving[index].progress = leaving[index].progress;
    }

    state.layers.resize(animator.layers.size());
    for (std::size_t index = 0; index < animator.layers.size(); ++index) {
        const AnimatorComponent3D::Layer& layer = animator.layers[index];
        State::Layer& saved = state.layers[index];
        saved.name = layer.name;
        saved.weight = layer.settings.weight;
        saved.target = layer.target;
        saved.rate = layer.rate;
        saved.player = layer.player ? std::optional(layer.player->save()) : std::nullopt;
    }

    state.leaves.clear();
    for (const std::unique_ptr<AnimatorComponent3D::TreeLeaf>& leaf : animator.treeLeaves) {
        state.leaves.push_back({
            .key = leaf->key,
            .clip = leaf->player->getClip().getName(),
            .mask = leaf->mask,
            .weight = leaf->weight,
            .additive = leaf->additive,
            .shows = leaf->shows,
            .group = leaf->group,
            .player = leaf->player->save(),
        });
    }

    state.treeWeight = animator.treeWeight;
    state.blendParameter = animator.blendParameter;

    const std::size_t modifierCount = animator.modifiers ? animator.modifiers->entries.size() : 0;
    state.modifiers.resize(modifierCount);
    state.rested = modifierCount > 0 && animator.modifiers->rested;
    for (std::size_t index = 0; index < modifierCount; ++index) {
        const AnimatorComponent3D::Modifier& entry = animator.modifiers->entries[index];
        State::Modifier& saved = state.modifiers[index];
        saved.name = entry.name;
        saved.weight = entry.weight;
        saved.target = entry.target;
        saved.rate = entry.rate;
        entry.modifier->save(saved.values);
    }

    state.origin = animator.node.getTree().getOrigin();
}

// The layers are what the app set up, so a restore takes back their weights and players and never adds or removes one. The tracks of plugins tell the rests of the clips that start again before the restore checks or changes anything, since a plugin may run code of the app meanwhile.
void Animator3D::restore(const State& state) {
    AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    const bool playsAnother = !animator.player || animator.player->getClip().getName() != state.clip;
    const bool starts = animator.clip != state.clip || (state.player && playsAnother);
    std::shared_ptr<const Clip3D> played = starts ? animator.findClip(state.clip) : nullptr;
    std::vector<std::shared_ptr<const Clip3D>> sources;
    if (animator.restartsLeaving(state, starts)) {
        for (const State::Leaving& saved : state.leaving) {
            sources.push_back(animator.findClip(saved.clip));
        }
    }

    std::optional<AnimatorComponent3D::AskedTracks> asked = animator.askTracks(played, sources);
    if (!asked) {
        return;
    }

    const bool sameLayers = std::ranges::equal(animator.layers, state.layers, [](const AnimatorComponent3D::Layer& layer, const State::Layer& saved) { return layer.name == saved.name; });
    if (!sameLayers) {
        throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds other layers than the state it restores. Restore a state into an animator with the same layers, added in the same order.");
    }

    const std::span<const AnimatorComponent3D::Modifier> modifiers = animator.modifiers ? std::span<const AnimatorComponent3D::Modifier>(animator.modifiers->entries) : std::span<const AnimatorComponent3D::Modifier>();
    const bool sameModifiers = std::ranges::equal(modifiers, state.modifiers, [](const AnimatorComponent3D::Modifier& entry, const State::Modifier& saved) { return entry.name == saved.name; });
    if (!sameModifiers) {
        throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds other skeleton modifiers than the state it restores. Restore a state into an animator with the same modifiers, added in the same order.");
    }

    // Every clip that plays in the state, of the layers and then of the animator, must be one the animator holds.
    for (std::size_t index = 0; index <= animator.layers.size(); ++index) {
        const bool ofLayer = index < animator.layers.size();
        const std::string& clip = ofLayer ? animator.layers[index].settings.clip : state.clip;
        const bool plays = ofLayer ? state.layers[index].player.has_value() : state.player.has_value();
        if (plays && !animator.findClip(clip)) {
            throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds no clip named \"" + clip + "\", which plays in the state it restores. Add the clip to the animator first.");
        }
    }
    for (const State::Leaving& saved : state.leaving) {
        if (!animator.findClip(saved.clip)) {
            throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds no clip named \"" + saved.clip + "\", which plays in the state it restores. Add the clip to the animator first.");
        }
    }

    for (const State::Leaf& saved : state.leaves) {
        if (!animator.findClip(saved.clip)) {
            throw std::invalid_argument("The animator of \"" + component.getNode().getPath() + "\" holds no clip named \"" + saved.clip + "\", which plays in the state it restores. Add the clip to the animator first.");
        }
        animator.checkTreeMask(animator.skeleton.get(), saved.mask);
    }

    animator.options = state.options;
    animator.holding = state.holding;
    if (starts) {
        animator.clip = state.clip;
        animator.play(std::move(played), std::move(asked->entering));
    }
    // The start of a clip keeps how the clip before it played, which a restore takes from the state instead.
    animator.options = state.options;
    if (state.player) {
        animator.player->restore(*state.player);
    }
    animator.speedTarget = state.speedTarget;
    animator.speedRate = state.speedRate;
    animator.restoreLeaving(state, std::move(asked->leaving));

    for (std::size_t index = 0; index < animator.layers.size(); ++index) {
        AnimatorComponent3D::Layer& layer = animator.layers[index];
        const State::Layer& saved = state.layers[index];
        layer.settings.weight = saved.weight;
        layer.target = saved.target;
        layer.rate = saved.rate;
        if (saved.player) {
            if (!layer.player) {
                animator.startLayer(layer);
            }

            layer.player->restore(*saved.player);
        }
    }

    animator.restoreTree(state);
    animator.blendParameter = state.blendParameter;
    const math::DVec3 moved = animator.node.getTree().getOrigin() - state.origin;
    for (std::size_t index = 0; index < state.modifiers.size(); ++index) {
        AnimatorComponent3D::Modifier& entry = animator.modifiers->entries[index];
        const State::Modifier& saved = state.modifiers[index];
        entry.modifier->restore(saved.values);
        if (moved != math::DVec3{}) {
            // The state holds no target, so the target stays where it stands now.
            const SkeletonModifier3D::Target target = entry.modifier->getTarget();
            entry.modifier->shiftOrigin(moved);
            entry.modifier->target = target;
        }

        entry.weight = saved.weight;
        entry.target = saved.target;
        entry.rate = saved.rate;
    }

    if (animator.modifiers) {
        animator.modifiers->rested = state.rested;
    }
}

std::uint64_t Animator3D::computeStateHash() const {
    const AnimatorComponent3D::Animator& animator = AnimatorComponent3D::find(component).animator;
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(static_cast<std::uint64_t>(animator.clip.size()));
    hash.mix(animator.clip);
    hash.mix(std::bit_cast<std::uint32_t>(animator.options.speed));
    hash.mix(static_cast<std::uint64_t>(animator.options.loop));
    hash.mix(animator.options.paused ? 1U : 0U);
    hash.mix(animator.options.time ? 1U : 0U);
    hash.mix(std::bit_cast<std::uint32_t>(animator.options.time.value_or(0.0F)));
    hash.mix(animator.holding ? 1U : 0U);
    hash.mix(animator.player ? 1U : 0U);
    if (animator.player) {
        animator.player->save().mix(hash);
    }
    hash.mix(std::bit_cast<std::uint32_t>(animator.speedTarget));
    hash.mix(std::bit_cast<std::uint32_t>(animator.speedRate));

    hash.mix(static_cast<std::uint64_t>(animator.leaving.getClips().size()));
    for (const AnimatorComponent3D::LeavingClip& leaver : animator.leaving.getClips()) {
        const std::string& name = leaver.player->getClip().getName();
        hash.mix(static_cast<std::uint64_t>(name.size()));
        hash.mix(name);
        leaver.player->save().mix(hash);
        leaver.progress.mix(hash);
    }

    for (const AnimatorComponent3D::Layer& layer : animator.layers) {
        hash.mix(std::bit_cast<std::uint32_t>(layer.settings.weight));
        hash.mix(std::bit_cast<std::uint32_t>(layer.target));
        hash.mix(std::bit_cast<std::uint32_t>(layer.rate));
        hash.mix(layer.settings.sync ? 1U : 0U);
        hash.mix(layer.settings.holding ? 1U : 0U);
        hash.mix(layer.player ? 1U : 0U);
        if (layer.player) {
            layer.player->save().mix(hash);
        }
    }
    for (const std::unique_ptr<AnimatorComponent3D::TreeLeaf>& leaf : animator.treeLeaves) {
        hash.mix(leaf->key);
        hash.mix(std::bit_cast<std::uint32_t>(leaf->weight));
        hash.mix(leaf->additive ? 1U : 0U);
        hash.mix(leaf->shows ? 1U : 0U);
        hash.mix(static_cast<std::uint64_t>(leaf->group.value_or(std::numeric_limits<std::size_t>::max())));
        leaf->player->save().mix(hash);
    }
    hash.mix(std::bit_cast<std::uint32_t>(animator.treeWeight));
    hash.mix(std::bit_cast<std::uint32_t>(animator.blendParameter.x));
    hash.mix(std::bit_cast<std::uint32_t>(animator.blendParameter.y));
    if (animator.modifiers) {
        std::vector<float> values;
        hash.mix(animator.modifiers->rested ? 1U : 0U);
        for (const AnimatorComponent3D::Modifier& entry : animator.modifiers->entries) {
            hash.mix(std::bit_cast<std::uint32_t>(entry.weight));
            hash.mix(std::bit_cast<std::uint32_t>(entry.target));
            hash.mix(std::bit_cast<std::uint32_t>(entry.rate));
            entry.modifier->save(values);
            hash.mix(static_cast<std::uint64_t>(values.size()));
            for (const float value : values) {
                hash.mix(std::bit_cast<std::uint32_t>(value));
            }
        }
    }

    return hash.getValue();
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

double Animator3D::StateGraphTarget::getTime() const {
    return animator.getTime();
}

double Animator3D::StateGraphTarget::getElapsed() const {
    return animator.getElapsed();
}

float Animator3D::StateGraphTarget::getCycleDuration() const {
    const std::shared_ptr<const Clip3D> playing = animator.getPlayingClip();
    return playing ? playing->getDuration() : 0.0F;
}

bool Animator3D::StateGraphTarget::canBlend() const {
    return true;
}

float Animator3D::StateGraphTarget::getDuration(std::string_view clip) const {
    const std::shared_ptr<const Clip3D> found = AnimatorComponent3D::find(animator.getComponent()).animator.findClip(clip);
    return found ? found->getDuration() : 0.0F;
}

void Animator3D::StateGraphTarget::blend(std::span<const animation::BlendTree::Leaf> leaves, float weight) {
    AnimatorComponent3D::find(animator.getComponent()).animator.blendLeaves(leaves, weight);
}

// The clip of the state before plays on and fades out as the fade of the transition says, while the clip of the new state takes the loop mode of a state.
void Animator3D::StateGraphTarget::play(const std::string& clip, double share, const animation::StateGraph::Fade& fade) {
    animator.requireClip(clip);
    AnimatorComponent3D::Animator& state = AnimatorComponent3D::find(animator.getComponent()).animator;
    if (!state.crossfade(clip, {.seconds = fade.seconds, .curve = fade.curve, .sync = fade.sync})) {
        return;
    }

    animator.setLoop(animation::Loop::Loop);
    animator.setTime(static_cast<float>(share * static_cast<double>(getCycleDuration())));
}

} // namespace haylen::animation3d
