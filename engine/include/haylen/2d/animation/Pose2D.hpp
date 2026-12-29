#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/BoneMask2D.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::animation2d {

// The state of one character of a skeleton: the local pose of each bone, the attachment, color and deform of each slot, the draw order, the skin, the targets and mixes of inverse kinematics, the values of the channels of the tracks of plugins, and the world transforms that `computeWorldTransforms` gives the bones. Clips sample into it, `Animator2D` mixes them, and `graphics2d::SkeletonRenderer2D` draws its slots.
class Pose2D final {
  public:
    struct BonePose {
        math::Vec2 position{};
        float rotation = 0.0F;
        math::Vec2 scale{1.0F, 1.0F};
    };

    struct SlotPose {
        const Skeleton2D::Attachment* attachment = nullptr;
        math::Color color = math::Color::white();

        // The offsets a deform track gives the vertices of a mesh, two floats each, empty without a deform.
        std::vector<float> deform;
    };

    // The parts of a pose that clips write, which a crossfade keeps a copy of to blend between two clips.
    struct Snapshot {
        std::vector<BonePose> bones;
        std::vector<SlotPose> slots;
        std::vector<std::size_t> drawOrder;
        std::vector<float> ikMixes;
        std::vector<bool> ikBends;
        std::vector<math::Vec4> channels;
    };

    // Starts at the rest pose, with the world transforms computed. Throws `std::invalid_argument` without a skeleton.
    explicit Pose2D(std::shared_ptr<const Skeleton2D> poseSkeleton);

    [[nodiscard]] const Skeleton2D& getSkeleton() const noexcept {
        return *skeleton;
    }
    [[nodiscard]] const std::shared_ptr<const Skeleton2D>& getSkeletonPointer() const noexcept {
        return skeleton;
    }

    // Each throws `std::invalid_argument` for a name the skeleton lacks. The attachment of a slot, or none for an empty name, is the one that the slot starts every pose with, which the clips change, so a hat that the app gives a character stays while an animator plays, until the app sets another one or a skin, which gives every slot the attachment that the skeleton names for it.
    void setSkin(std::string_view name);
    void setAttachment(std::string_view slot, std::string_view name);
    [[nodiscard]] const std::string& getSkin() const noexcept;

    // Makes an inverse kinematics constraint reach a point in the world instead of its target bone, until cleared, and sets the mix it starts every pose with, which its tracks change.
    void setIkTarget(std::string_view constraint, math::Vec2 point);
    void clearIkTarget(std::string_view constraint);
    void setIkMix(std::string_view constraint, float value);

    // Puts every bone, slot and constraint back at the rest pose of the skeleton, with the attachments, the mixes and the rests of channels that the pose was given.
    void setRest();

    // Composes the world transform of every bone from its local pose, then solves the constraints.
    void computeWorldTransforms();

    // Composes the world transforms from the local poses alone, without the constraints, of every bone or of the bones from the first up to the end, whose parents hold theirs already, such as after a skeleton modifier moved bones that the constraints had solved.
    void composeWorldTransforms();
    void composeWorldTransforms(std::size_t first, std::size_t end);

    void save(Snapshot& snapshot) const;
    void restore(const Snapshot& snapshot);

    // Makes the pose the blend of the clips sampled into `from` and into this pose by the share `mix`, put over `base` by the share `weight` and the shares of the mask, where switches such as attachments and the bends of inverse kinematics come from the clip that holds more than half, and a deform fades with the attachment it belongs to. Throws `std::invalid_argument` for a mask of another skeleton than the pose.
    void blend(const Snapshot& base, const Snapshot& from, float mix, float weight, const BoneMask2D& mask = {});

    // The world transform of a bone and its point, rotation and scale, as of the last `computeWorldTransforms`.
    [[nodiscard]] const math::Transform2D& getBoneWorld(std::size_t bone) const noexcept {
        return worlds[bone];
    }
    [[nodiscard]] std::optional<std::size_t> findBone(std::string_view name) const noexcept {
        return skeleton->findBone(name);
    }
    [[nodiscard]] BonePose& getBonePose(std::size_t bone) noexcept {
        ++revision;
        return bones[bone];
    }
    [[nodiscard]] const BonePose& getBonePose(std::size_t bone) const noexcept {
        return bones[bone];
    }

    // The local poses of every bone, in the order of the bones of the skeleton.
    [[nodiscard]] std::span<BonePose> getBonePoses() noexcept {
        ++revision;
        return bones;
    }
    [[nodiscard]] std::span<const BonePose> getBonePoses() const noexcept {
        return bones;
    }

    // Returns the point attachment of a slot in the world, or nothing when the slot shows another kind.
    [[nodiscard]] std::optional<math::Vec2> getPoint(std::string_view slot) const;

    // The slots in the order they draw, and the attachment, color and deform each one shows.
    [[nodiscard]] std::span<const std::size_t> getDrawOrder() const noexcept {
        return drawOrder;
    }
    [[nodiscard]] const SlotPose& getSlotPose(std::size_t slot) const noexcept {
        return slots[slot];
    }

    // The values of the channels of the skeleton, in the order of `Skeleton2D::getChannels`, which are the rest of each channel where no clip keys it.
    [[nodiscard]] std::span<const math::Vec4> getChannels() const noexcept {
        return channels;
    }

    // The value of the target of a track of a plugin. Throws `std::invalid_argument` for a target that no clip of the skeleton keys.
    [[nodiscard]] math::Vec4 getChannel(std::string_view track, std::string_view target) const;

    // Sets the rest of the target of a track of a plugin, zero until then, which every pose starts with and the clips change, so a crossfade and a layer blend a target that a clip leaves unkeyed toward it. An animator sets the rest that the track reports. Throws as `getChannel` does.
    void setChannelRest(std::string_view track, std::string_view target, math::Vec4 value);

    // Grows with every call that changes the pose or may change it, besides its place, its scale and its color, so an animator tells a pose that nobody touched.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // The place of the root of the skeleton in the world, and a color that multiplies every slot.
    math::Vec2 position{};
    float rotation = 0.0F;
    math::Vec2 scale{1.0F, 1.0F};
    math::Color color = math::Color::white();

  private:
    friend class Clip2D;

    [[nodiscard]] std::size_t findIkConstraint(std::string_view name) const;
    [[nodiscard]] std::size_t findChannel(std::string_view track, std::string_view target) const;

    // Gives every slot the attachment that the skeleton names for it in the skin as the one it starts with.
    void takeSkinAttachments();

    // Shows an attachment in a slot, whose deform belongs to the attachment it showed before.
    void showAttachment(std::size_t slot, const Skeleton2D::Attachment* attachment);

    // Blends the offsets of a slot that shows its attachment already, where a pose that shows another one, as the clip on top did with `posed`, has them at zero.
    static void blendDeform(SlotPose& to, const Skeleton2D::Attachment* posed, const SlotPose& faded, const SlotPose& under, float mix, float share);
    void solveIk(std::size_t constraint);
    void solveTransform(const Skeleton2D::TransformConstraint& constraint);

    // The world transform that places a bone, its parent or the root.
    [[nodiscard]] math::Transform2D getParentWorld(std::size_t bone) const noexcept;

    // The sense of turns under a transform, -1 for a mirrored one, such as that of a character that faces the other way.
    [[nodiscard]] static float getHandedness(const math::Transform2D& world) noexcept;

    // Turns a bone so its x axis lies along `worldAngle` in the world, mixed by the share. A bone whose parent is scaled to nothing has no direction in the world and stays as it is.
    void aimBone(std::size_t bone, float worldAngle, float mix);
    [[nodiscard]] float worldAngleOf(std::size_t bone) const noexcept;

    std::shared_ptr<const Skeleton2D> skeleton;
    std::size_t skin = 0;
    std::vector<BonePose> bones;
    std::vector<math::Transform2D> worlds;
    std::vector<SlotPose> slots;
    std::vector<std::size_t> drawOrder;
    std::vector<float> ikMixes;
    std::vector<math::Vec4> channels;
    std::vector<math::Vec4> channelRests;
    std::vector<float> ikRestMixes;

    // The attachment that each slot starts every pose with.
    std::vector<const Skeleton2D::Attachment*> restAttachments;
    std::vector<bool> ikBends;
    std::vector<std::optional<math::Vec2>> ikTargets;
    std::uint64_t revision = 0;
};

} // namespace haylen::animation2d
