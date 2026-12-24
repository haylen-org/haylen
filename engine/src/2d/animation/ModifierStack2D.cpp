#include "2d/animation/ModifierStack2D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <exception>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/2d/animation/ModifierPose2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"

namespace haylen::animation2d {

ModifierStack2D::ModifierStack2D(nodes2d::Node2D owner, std::shared_ptr<Pose2D> animated) noexcept : node(std::move(owner)), pose(std::move(animated)) {}

void ModifierStack2D::add(std::string_view name, std::shared_ptr<SkeletonModifier2D> modifier, float weight) {
    if (name.empty()) {
        throw std::invalid_argument(std::format("A skeleton modifier of the animator of \"{}\" needs a name.", node.getPath()));
    }
    if (!modifier) {
        throw std::invalid_argument(std::format("The skeleton modifier \"{}\" of the animator of \"{}\" needs a modifier.", name, node.getPath()));
    }
    if (!(weight >= 0.0F && weight <= 1.0F)) {
        throw std::invalid_argument(std::format("The weight of the skeleton modifier \"{}\" must be from 0 to 1, while it was given {}.", name, weight));
    }
    if (std::ranges::find(entries, name, &Entry::name) != entries.end()) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds a skeleton modifier named \"{}\" already. Give the modifier another name.", node.getPath(), name));
    }
    if (!modifier->holder.expired()) {
        throw std::invalid_argument(std::format("The skeleton modifier \"{}\" of the animator of \"{}\" is in an animator already, whose skeleton it is bound to. Make a modifier of its own for each animator, or remove it from the other one first.", name, node.getPath()));
    }

    if (pose) {
        modifier->bind(pose->getSkeleton());
    }

    modifier->holder = weak_from_this();
    entries.push_back({.name = std::string(name), .modifier = std::move(modifier), .weight = weight, .target = weight});
}

// The last modifier that leaves gives the pose back as the clips wrote it, since no update moves a pose that no clip plays. The pose that the modifiers move stays, since a modifier may take itself out while it moves that pose.
void ModifierStack2D::remove(std::string_view name) {
    const auto found = std::ranges::find(entries, name, &Entry::name);
    if (found == entries.end()) {
        return;
    }

    found->modifier->holder.reset();
    entries.erase(found);
    if (entries.empty()) {
        if (pose) {
            copyClipped(*pose);
        }

        clipped.clear();
        moving = false;
    }
}

std::shared_ptr<SkeletonModifier2D> ModifierStack2D::find(std::string_view name) const {
    const auto found = std::ranges::find(entries, name, &Entry::name);
    return found != entries.end() ? found->modifier : nullptr;
}

std::vector<std::string> ModifierStack2D::getNames() const {
    std::vector<std::string> names;
    for (const Entry& entry : entries) {
        names.push_back(entry.name);
    }

    return names;
}

float ModifierStack2D::getWeight(std::string_view name) const {
    return entries[locate(name)].weight;
}

void ModifierStack2D::fade(std::string_view name, float weight, float seconds) {
    Entry& entry = entries[locate(name)];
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

bool ModifierStack2D::isMoving() const noexcept {
    return moving || std::ranges::any_of(entries, [](const Entry& entry) { return entry.weight != entry.target; });
}

// A modifier that refuses the new skeleton, whatever its error, such as the one of a plugin, keeps the skeleton as it was, so every modifier binds back to that skeleton.
void ModifierStack2D::bind(const Skeleton2D& skeleton) const {
    try {
        for (const Entry& entry : entries) {
            entry.modifier->bind(skeleton);
        }
    } catch (const std::exception&) {
        if (pose) {
            for (const Entry& entry : entries) {
                entry.modifier->bind(pose->getSkeleton());
            }
        }
        throw;
    }
}

void ModifierStack2D::follow(std::shared_ptr<Pose2D> value) noexcept {
    pose = std::move(value);
    clipped.clear();
    moving = false;
}

void ModifierStack2D::advance(float seconds) noexcept {
    deltaSeconds = seconds;
    written = false;
    for (Entry& entry : entries) {
        const float step = entry.rate * seconds;
        entry.weight = entry.weight < entry.target ? std::min(entry.target, entry.weight + step) : std::max(entry.target, entry.weight - step);
    }
}

void ModifierStack2D::run() {
    const std::shared_ptr<Pose2D> animated = pose;
    if (!animated || entries.empty()) {
        return;
    }

    if (!moved || moved->getSkeletonPointer() != animated->getSkeletonPointer()) {
        moved.emplace(animated->getSkeletonPointer());
    }
    if (written || clipped.empty()) {
        const std::span<const Pose2D::BonePose> bones = animated->getBonePoses();
        clipped.assign(bones.begin(), bones.end());
        written = false;
    }

    std::ranges::copy(clipped, moved->getBonePoses().begin());
    moved->position = animated->position;
    moved->rotation = animated->rotation;
    moved->scale = animated->scale;
    running.clear();
    for (const Entry& entry : entries) {
        running.push_back({.modifier = entry.modifier, .weight = entry.weight});
    }

    moving = false;
    try {
        if (!applyAll(animated)) {
            return;
        }
    } catch (const std::exception&) {
        if (pose) {
            copyClipped(*pose);
        }

        throw;
    }

    // The last modifier that left while the modifiers ran gave the pose back as the clips wrote it.
    if (!clipped.empty()) {
        std::ranges::copy(moved->getBonePoses(), animated->getBonePoses().begin());
        animated->composeWorldTransforms();
    }
}

// A node scaled to zero shows no bone and no place in the world lies in its space, so its pose stays as the clips wrote it.
bool ModifierStack2D::applyAll(const std::shared_ptr<Pose2D>& animated) {
    const math::Transform2D world = node.getWorldTransform();
    if (!world.isInvertible()) {
        rested = true;
        return true;
    }

    const bool starting = std::exchange(rested, false);
    for (const Running& step : running) {
        if (starting) {
            step.modifier->reset();
        }
        if (step.weight > 0.0F) {
            apply(step, world);
        }

        // A modifier may run code of the app, which may end the animator or give it another skeleton, whose bones the modifiers after it are bound to.
        if (pose != animated) {
            return false;
        }
    }

    return true;
}

// The bones that the clips wrote belong to the skeleton of the pose, since another pose of the animator clears them.
void ModifierStack2D::copyClipped(Pose2D& copy) const {
    if (!written && !clipped.empty()) {
        std::ranges::copy(clipped, copy.getBonePoses().begin());
        copy.composeWorldTransforms();
    }
}

void ModifierStack2D::apply(const Running& step, const math::Transform2D& world) {
    const std::span<Pose2D::BonePose> bones = moved->getBonePoses();
    const bool mixes = step.weight < 1.0F;
    if (mixes) {
        before.assign(bones.begin(), bones.end());
    }

    ModifierPose2D view(*moved, world, deltaSeconds);
    step.modifier->apply(view);
    moving = moving || step.modifier->isMoving();
    if (!mixes) {
        return;
    }

    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        const Pose2D::BonePose& from = before[bone];
        Pose2D::BonePose& to = bones[bone];
        const nodes2d::NodePlacement2D mixed = nodes2d::NodePlacement2D::lerp({.position = from.position, .rotation = from.rotation, .scale = from.scale}, {.position = to.position, .rotation = to.rotation, .scale = to.scale}, step.weight);
        to = {.position = mixed.position, .rotation = mixed.rotation, .scale = mixed.scale};
    }
}

void ModifierStack2D::save(Animator2D::State& state) const {
    state.rested = rested && !entries.empty();
    state.modifiers.resize(entries.size());
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Entry& entry = entries[index];
        Animator2D::State::Modifier& saved = state.modifiers[index];
        saved.name = entry.name;
        saved.weight = entry.weight;
        saved.target = entry.target;
        saved.rate = entry.rate;
        entry.modifier->save(saved.values);
    }
}

bool ModifierStack2D::holds(std::span<const Animator2D::State::Modifier> states) const noexcept {
    return std::ranges::equal(entries, states, [](const Entry& entry, const Animator2D::State::Modifier& saved) { return entry.name == saved.name; });
}

void ModifierStack2D::restore(const Animator2D::State& state) {
    rested = state.rested;
    for (std::size_t index = 0; index < state.modifiers.size(); ++index) {
        const Animator2D::State::Modifier& saved = state.modifiers[index];
        Entry& entry = entries[index];
        entry.modifier->restore(saved.values);
        entry.weight = saved.weight;
        entry.target = saved.target;
        entry.rate = saved.rate;
    }
}

void ModifierStack2D::mix(core::Fnv1a<std::uint64_t>& hash) const {
    std::vector<float> values;
    hash.mix(rested && !entries.empty() ? 1U : 0U);
    for (const Entry& entry : entries) {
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

std::size_t ModifierStack2D::locate(std::string_view name) const {
    const auto found = std::ranges::find(entries, name, &Entry::name);
    if (found == entries.end()) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds no skeleton modifier named \"{}\".", node.getPath(), name));
    }

    return static_cast<std::size_t>(found - entries.begin());
}

} // namespace haylen::animation2d
