#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Body.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

class SkeletonRest3D;

// The kind `trackedBody`: moves the body of an avatar as a session of XR tracks the body of the person. Each joint of the body that the settings map to a bone turns that bone as the person turned the joint from the pose of a T, whatever the axes and the rest pose of the skeleton are, and the hips go where the person is. The target is the node that places the space of the session in the world, such as the origin of the rig of XR. A joint that the runtime does not track leaves its bone as the clips wrote it, such as the legs that walk under the tracked upper body of a person who sits, and an untracked body leaves the whole pose.
class TrackedBody3D final : public SkeletonModifier3D {
  public:
    struct Settings {
        // The bones of the avatar that the joints of the body move, by the names of the humanoid profile.
        std::map<xr::Body::Joint, std::string> bones{};

        // The way that the avatar looks and the way up in its rest pose, in the space of the skeleton.
        math::Vec3 forward{0.0F, 0.0F, 1.0F};
        math::Vec3 up = math::Vec3::up();

        // The height of the avatar in heights of the person, so the hips of a tall avatar stand high and walk far.
        float scale = 1.0F;

        // Whether the hips go where the person is, or stay where the clips have them while the bones turn.
        bool move = true;

        // The confidence from which a joint moves its bone, so the joints that the runtime guesses leave the pose of the clips.
        float minConfidence = 0.0F;
    };

    // Throws `std::invalid_argument` for no bones, a forward and an up direction that are not finite or run along each other, a scale that is not above zero and a confidence outside 0 to 1.
    explicit TrackedBody3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks and a bone that two joints move.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `bones`, an object of names of bones by the names of the joints of the body of `haylen.xr`, `forward`, `up`, `scale`, `move` and `minConfidence` of a description.
    [[nodiscard]] static std::shared_ptr<TrackedBody3D> read(const core::JsonReader& description);

  private:
    // A joint and its bone with the rotation that takes the pose of a T of the person into the rotation of the bone in the space of the skeleton.
    struct Mapped {
        xr::Body::Joint joint = xr::Body::Joint::Hips;
        std::size_t bone = 0;
        math::Quat offset{};
    };

    // A joint of an arm or of a leg with the joint that it points at and the direction it points in the pose of a T.
    struct Limb {
        xr::Body::Joint joint = xr::Body::Joint::LeftUpperArm;
        xr::Body::Joint next = xr::Body::Joint::LeftLowerArm;
        math::Vec3 direction{};
    };

    [[nodiscard]] static const Limb* findLimb(xr::Body::Joint joint) noexcept;

    // The rotation that brings the bone of a joint at rest, on an avatar turned to look along negative z, into the pose of a T, none for a joint outside the limbs.
    [[nodiscard]] math::Quat align(const Skeleton3D& skeleton, const SkeletonRest3D& rest, xr::Body::Joint joint, const math::Quat& facing) const;

    Settings settings;
    std::vector<Mapped> mapped;
};

} // namespace haylen::animation3d
