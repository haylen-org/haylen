#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/animation/Ground3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Body.hpp"
#include "haylen/xr/Face.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::animation3d {

// The pose that a skeleton modifier moves in one update: the local transform of each bone, the transform of each bone in the space of the skeleton, which is the space of the node of the animator and which the pose works out again only from the lowest bone that changed and only once it is read, the transform of the skeleton in the world, the seconds of the update and what surrounds the animator, the ground under it and the hands, the body and the face that XR tracks. Every bone is an index of the skeleton, and a bone out of range throws `std::out_of_range`.
class ModifierPose3D final {
  public:
    // What surrounds the animator in an update: the service of the ground that `castGround` casts against, while a plugin provides it, the tree of the node of the animator, and the hands, the body and the face of the person that a session of XR tracks.
    struct Surroundings {
        const Ground3D* ground = nullptr;
        const nodes3d::NodeTree3D* tree = nullptr;
        std::span<const xr::Hand> hands{};
        const xr::Body* body = nullptr;
        const xr::Face* face = nullptr;
    };

    // Moves the pose, whose skeleton space the world transform places, with room for the model transforms of every bone, in the surroundings given or in none. Throws `std::invalid_argument` for room of another size than the bones.
    ModifierPose3D(Pose3D& moved, std::span<math::Transform3D> modelRoom, const math::Transform3D& skeletonWorld, float seconds);
    ModifierPose3D(Pose3D& moved, std::span<math::Transform3D> modelRoom, const math::Transform3D& skeletonWorld, float seconds, Surroundings around);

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

    // The local transforms of every bone, as the modifiers before left them.
    [[nodiscard]] std::span<const math::Transform3D> getTransforms() const noexcept {
        return pose.getLocalTransforms();
    }
    [[nodiscard]] const math::Transform3D& getTransform(std::size_t bone) const;
    void setTransform(std::size_t bone, const math::Transform3D& value);

    // The transform of the bone in the space of the skeleton.
    [[nodiscard]] const math::Transform3D& getModelTransform(std::size_t bone);

    // Sets the local transform of the bone so its transform in the space of the skeleton becomes the value, under its parent as it is. A bone under one that a clip scaled to zero, such as a hidden weapon, shows nowhere and keeps its transform.
    void setModelTransform(std::size_t bone, const math::Transform3D& value);

    // Turns the bone around its own position by a rotation in the space of the skeleton, so the bones under it follow.
    void rotateModel(std::size_t bone, const math::Quat& rotation);

    // The transform of the target in the space of the skeleton: the world transform of its node while the node lives, or else its transform. It undoes `getWorld() * placed` at any scale of the skeleton but zero, also one that differs between axes.
    [[nodiscard]] math::Transform3D resolve(const SkeletonModifier3D::Target& target) const;

    // Casts a ray in the world against the ground under the animator, among the categories of collision that it names or among every category for none, and returns the closest hit within its length. It finds none without a hit, for an animator outside a tree and while no plugin provides the ground. Throws `std::invalid_argument` for a name of a category that the app lacks.
    [[nodiscard]] std::optional<Ground3D::Hit> castGround(const math::Ray3D& ray, std::span<const std::string> categories) const;

    // The hand of the side that a session of XR tracks in this update, or null while none tracks it.
    [[nodiscard]] const xr::Hand* findHand(xr::SessionClient::Handedness side) const noexcept;

    // The body and the face of the person that a session of XR tracks in this update, or null while none tracks them.
    [[nodiscard]] const xr::Body* findBody() const noexcept;
    [[nodiscard]] const xr::Face* findFace() const noexcept;

    // The direction from a bone toward its first child in the rest pose, in the space of the bone, which joints twist around, or the bone's y axis for a bone without a child away from it.
    [[nodiscard]] math::Vec3 getBoneAxis(std::size_t bone) const;

  private:
    // Returns the transform that the holder places at `placed`, so `holder * result` is `placed`, at any scale of the holder but zero.
    [[nodiscard]] static math::Transform3D toLocal(const math::Transform3D& holder, const math::Transform3D& placed);

    void requireBone(std::size_t bone) const;

    Pose3D& pose;
    std::span<math::Transform3D> model;
    math::Transform3D world;
    float deltaSeconds = 0.0F;
    Surroundings surroundings;

    // How many bones from the first have model transforms of the locals as they are.
    std::size_t clean = 0;
};

} // namespace haylen::animation3d
