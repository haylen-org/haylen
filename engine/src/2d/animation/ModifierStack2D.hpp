#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/SkeletonModifier2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::animation2d {

// The skeleton modifiers of an animator with their weights, which the 2D animation plugin runs on the frame thread after the update phase, since a modifier reads nodes and may run code of the app, which no pool runs. The modifiers move a pose of their own, which takes the bones that the clips wrote, or that they wrote in an update before when the clips wrote none, so the modifiers never build on what they wrote, and whose bones reach the pose of the animator once they all ran. The stack follows the pose of its animator until that animator takes another one or leaves, which ends a run.
class ModifierStack2D final : public std::enable_shared_from_this<ModifierStack2D> {
  public:
    // Makes the stack of the animator of a node, whose pose is null without a skeleton.
    ModifierStack2D(nodes2d::Node2D owner, std::shared_ptr<Pose2D> animated) noexcept;

    ModifierStack2D(const ModifierStack2D&) = delete;
    ModifierStack2D& operator=(const ModifierStack2D&) = delete;

    // These work as the functions of `Animator2D` of the same names, with their errors.
    void add(std::string_view name, std::shared_ptr<SkeletonModifier2D> modifier, float weight);
    void remove(std::string_view name);
    [[nodiscard]] std::shared_ptr<SkeletonModifier2D> find(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getNames() const;
    [[nodiscard]] float getWeight(std::string_view name) const;
    void fade(std::string_view name, float weight, float seconds);

    [[nodiscard]] bool isEmpty() const noexcept {
        return entries.empty();
    }

    // Whether a modifier fades or still moves the pose by itself.
    [[nodiscard]] bool isMoving() const noexcept;

    // Binds every modifier to the skeleton, and binds them back to the skeleton of the pose when one of them throws, before it throws again.
    void bind(const Skeleton2D& skeleton) const;

    // Follows another pose of the animator, or none.
    void follow(std::shared_ptr<Pose2D> value) noexcept;

    // Moves the weights toward their targets by the seconds of an update, which the next run takes, and tells that the clips wrote the pose in it.
    void advance(float seconds) noexcept;
    void markWritten() noexcept {
        written = true;
    }

    // Runs the modifiers in their order over the bones that the clips wrote and hands the pose of the animator what they left. A modifier that throws leaves that pose as the clips wrote it last. The run walks a copy of the list, so a modifier that adds or removes modifiers changes the next update.
    void run();

    // Makes the modifiers start from the pose as it is with the next run, since the node of the animator is off.
    void rest() noexcept {
        rested = true;
    }

    // Gives a pose of the same skeleton that holds the bones of the pose of the animator the ones that the clips wrote last. Bones that no run moved since are those already.
    void copyClipped(Pose2D& copy) const;

    // Copies the weights and what the modifiers keep into the state, reusing its memory, and takes them back into the same modifiers, which `holds` tells.
    void save(Animator2D::State& state) const;
    [[nodiscard]] bool holds(std::span<const Animator2D::State::Modifier> states) const noexcept;
    void restore(const Animator2D::State& state);
    void mix(core::Fnv1a<std::uint64_t>& hash) const;

  private:
    // A modifier with its weight, which fades to its target weight at a rate of weight per second.
    struct Entry {
        std::string name{};
        std::shared_ptr<SkeletonModifier2D> modifier{};
        float weight = 1.0F;
        float target = 1.0F;
        float rate = 0.0F;
    };

    struct Running {
        std::shared_ptr<SkeletonModifier2D> modifier{};
        float weight = 0.0F;
    };

    // The place of the modifier of the name in the list. Throws `std::invalid_argument` for a name of no modifier.
    [[nodiscard]] std::size_t locate(std::string_view name) const;

    // Runs every modifier over the pose of the stack, and returns whether the animator still holds the pose that the run began with.
    [[nodiscard]] bool applyAll(const std::shared_ptr<Pose2D>& animated);

    // Runs one modifier over the pose of the stack and mixes what it wrote by its weight.
    void apply(const Running& step, const math::Transform2D& world);

    nodes2d::Node2D node;
    std::shared_ptr<Pose2D> pose;
    std::vector<Entry> entries;

    // The pose that the modifiers move, the bones that the clips wrote last, the bones before a modifier that mixes and the modifiers of a run, all of which the next run reuses.
    std::optional<Pose2D> moved;
    std::vector<Pose2D::BonePose> clipped;
    std::vector<Pose2D::BonePose> before;
    std::vector<Running> running;
    float deltaSeconds = 0.0F;
    bool written = false;
    bool moving = false;

    // Whether the node of the animator was off or scaled to nothing, after which the modifiers start from the pose as it is, wherever the node stands then.
    bool rested = false;
};

} // namespace haylen::animation2d
