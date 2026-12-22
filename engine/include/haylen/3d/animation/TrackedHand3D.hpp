#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/animation/TwoBoneIk3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `trackedHand`: moves the hand of an avatar as a session of XR tracks a hand of the person, so the fingers of the avatar bend, spread and pinch with the fingers of the person. Each joint of the hand skeleton of XR that the settings map to a bone turns that bone so it points toward the next joint of its finger with the back of the hand where the person has it, and the wrist goes where the person holds the wrist, reached by the arm when the settings name it. The target is the node that places the space of the session in the world, such as the origin of the rig of XR, and while the hand is not tracked the modifier leaves the pose of the clips.
class TrackedHand3D final : public SkeletonModifier3D {
  public:
    // The arm that reaches the wrist, whose end is the bone of the wrist.
    struct Arm {
        std::string upper{};
        std::string middle{};
        math::Vec3 pole{};
    };

    struct Settings {
        xr::SessionClient::Handedness hand = xr::SessionClient::Handedness::Left;

        // The bones of the avatar that the joints of the hand skeleton of XR move, which name the wrist and any of the joints before the tips of the fingers.
        std::map<xr::Hand::Joint, std::string> bones{};

        // The direction in the space of the skeleton that the back of the hand faces in the rest pose, up for a hand that lies flat with its palm down.
        math::Vec3 up = math::Vec3::up();

        std::optional<Arm> arm{};
    };

    // Throws `std::invalid_argument` for a side that is neither left nor right, no bone for the wrist, a joint that has no joint after it on its finger, such as a tip or the palm, and an up direction that is zero or not finite.
    explicit TrackedHand3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks, a bone that two joints move and an arm whose bones do not hang above the wrist.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `hand`, `bones`, an object of names of bones by the names of the joints of `haylen.xr`, `up` and `arm`, `{upper, middle, pole}`, of a description.
    [[nodiscard]] static std::shared_ptr<TrackedHand3D> read(const core::JsonReader& description);

    // The joint that a joint of the hand skeleton of XR points toward: the next joint of its finger, or the base of the middle finger for the wrist.
    [[nodiscard]] static std::optional<xr::Hand::Joint> getNext(xr::Hand::Joint joint) noexcept;

  private:
    // A joint and its bone with the rotation that turns the frame of the joint, which looks along the finger with the back of the hand up, into the rotation of the bone in the space of the skeleton.
    struct Mapped {
        xr::Hand::Joint joint = xr::Hand::Joint::Wrist;
        xr::Hand::Joint next = xr::Hand::Joint::MiddleProximal;
        std::size_t bone = 0;
        math::Quat offset{};
    };

    // The rest transforms of every bone in the space of the skeleton.
    [[nodiscard]] static std::vector<math::Transform3D> restModels(const Skeleton3D& skeleton);

    // The direction from a bone toward the first bone under it in the rest pose, or none for a bone without one away from it.
    [[nodiscard]] static std::optional<math::Vec3> restForward(const Skeleton3D& skeleton, std::span<const math::Transform3D> rest, std::size_t bone);

    Settings settings;
    std::vector<Mapped> mapped;
    std::unique_ptr<TwoBoneIk3D> reach;
};

} // namespace haylen::animation3d
