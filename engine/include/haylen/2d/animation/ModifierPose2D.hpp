#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/animation/SkeletonModifier2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/math/Transform2D.hpp"

namespace haylen::animation2d {

// The pose that a skeleton modifier moves in one update: the place of each bone under its parent, the place of each bone in the space of the skeleton, which is the space of the node of the animator and which the pose works out again only from the lowest bone that changed and only once it is read, the transform of the skeleton in the world and the seconds of the update. Every bone is an index of the skeleton, and a bone out of range throws `std::out_of_range`. Lengths are in pixels, angles in radians, and y grows downward.
class ModifierPose2D final {
  public:
    // Moves the pose, whose skeleton space the world transform places. Throws `std::invalid_argument` for a world transform without an inverse, where no place of the world lies in the space of the skeleton.
    ModifierPose2D(Pose2D& moved, const math::Transform2D& skeletonWorld, float seconds);

    [[nodiscard]] const Skeleton2D& getSkeleton() const noexcept {
        return pose.getSkeleton();
    }
    [[nodiscard]] std::optional<std::size_t> findBone(std::string_view name) const noexcept;

    [[nodiscard]] float getDeltaSeconds() const noexcept {
        return deltaSeconds;
    }

    // The transform that takes the space of the skeleton into the world.
    [[nodiscard]] const math::Transform2D& getWorld() const noexcept {
        return world;
    }

    // The place of the bone under its parent, as the modifiers before left it.
    [[nodiscard]] nodes2d::NodePlacement2D getTransform(std::size_t bone) const;
    void setTransform(std::size_t bone, const nodes2d::NodePlacement2D& value);

    // The place of the bone in the space of the skeleton, without the shear that a parent scaled differently on each axis gives a turned bone.
    [[nodiscard]] nodes2d::NodePlacement2D getModelTransform(std::size_t bone);

    // Sets the place of the bone under its parent so its place in the space of the skeleton becomes the value, under its parent as it is. A bone under one that a clip scaled to zero, such as a hidden weapon, shows nowhere and keeps its place.
    void setModelTransform(std::size_t bone, const nodes2d::NodePlacement2D& value);

    // Turns the bone around its own position by an angle in the space of the skeleton, so the bones under it follow. A bone under one that is scaled to zero keeps its turn.
    void rotateModel(std::size_t bone, float radians);

    // The place of the target in the space of the skeleton: that of its node while the node lives, or else its own.
    [[nodiscard]] nodes2d::NodePlacement2D resolve(const SkeletonModifier2D::Target& target) const;

  private:
    void requireBone(std::size_t bone) const;

    // The transform of the bone in the space of the skeleton, worked out from the lowest bone that changed.
    [[nodiscard]] const math::Transform2D& compose(std::size_t bone);

    // The transform that holds the bone in the space of the skeleton, that of its parent or of the root of the pose.
    [[nodiscard]] math::Transform2D composeHolder(std::size_t bone);

    // Places the bone under its holder so it stands at the transform in the space of the skeleton, unless the holder is scaled to zero.
    void place(std::size_t bone, const math::Transform2D& model);

    Pose2D& pose;
    math::Transform2D world;
    math::Transform2D toSkeleton;
    float deltaSeconds = 0.0F;

    // How many bones from the first have transforms of their places as they are.
    std::size_t clean = 0;
};

} // namespace haylen::animation2d
