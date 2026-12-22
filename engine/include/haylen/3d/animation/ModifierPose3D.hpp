#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// The pose that a skeleton modifier moves in one update: the local transform of each bone, the transform of each bone in the space of the skeleton, which is the space of the node of the animator and which the pose works out again only from the lowest bone that changed and only once it is read, the transform of the skeleton in the world and the seconds of the update. Every bone is an index of the skeleton, and a bone out of range throws `std::out_of_range`.
class ModifierPose3D final {
  public:
    // Moves the pose, whose skeleton space the world transform places, with room for the model transforms of every bone. Throws `std::invalid_argument` for room of another size than the bones.
    ModifierPose3D(Pose3D& moved, std::span<math::Transform3D> modelRoom, const math::Transform3D& skeletonWorld, float seconds);

    [[nodiscard]] const Skeleton3D& getSkeleton() const noexcept {
        return pose.getSkeleton();
    }
    [[nodiscard]] std::optional<std::size_t> findBone(std::string_view name) const noexcept;

    [[nodiscard]] float getDeltaSeconds() const noexcept {
        return deltaSeconds;
    }

    // The transform that takes the space of the skeleton into the world.
    [[nodiscard]] const math::Transform3D& getWorld() const noexcept {
        return world;
    }

    [[nodiscard]] const math::Transform3D& getLocal(std::size_t bone) const;
    void setLocal(std::size_t bone, const math::Transform3D& value);

    // The transform of the bone in the space of the skeleton.
    [[nodiscard]] const math::Transform3D& getModel(std::size_t bone);

    // Sets the local transform of the bone so its transform in the space of the skeleton becomes the value, under its parent as it is.
    void setModel(std::size_t bone, const math::Transform3D& value);

    // Turns the bone around its own position by a rotation in the space of the skeleton, so the bones under it follow.
    void rotateModel(std::size_t bone, const math::Quat& rotation);

    // The transform of the target in the space of the skeleton: the world transform of its node while the node lives, or else its transform.
    [[nodiscard]] math::Transform3D resolve(const SkeletonModifier3D::Target& target) const;

    // The direction from a bone toward its first child in the rest pose, in the space of the bone, which joints twist around, or the bone's y axis for a bone without a child away from it.
    [[nodiscard]] math::Vec3 getBoneAxis(std::size_t bone) const;

  private:
    void requireBone(std::size_t bone) const;

    Pose3D& pose;
    std::span<math::Transform3D> model;
    math::Transform3D world;
    float deltaSeconds = 0.0F;

    // How many bones from the first have model transforms of the locals as they are.
    std::size_t clean = 0;
};

} // namespace haylen::animation3d
