#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Face.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `trackedFace`: moves the bones of the face of an avatar as a session of XR tracks the face of the person, for a face that bones move, such as a jaw, eyelids, eyes and the corners of the mouth, while the morph targets of a face take the weights of the expressions themselves. Each drive turns and shifts a bone as far as the person makes its expression, on top of the pose that the clips wrote, and the head turns as the person turns it when the settings name its bone. The target is the node that places the space of the session in the world, such as the origin of the rig of XR, and an untracked face leaves the pose of the clips.
class TrackedFace3D final : public SkeletonModifier3D {
  public:
    // What an expression at its full weight does to a bone: a turn by the angle in radians around the axis and a shift by the offset, both in the space of the skeleton at rest. The drives of one bone add up in their order.
    struct Drive {
        xr::Face::Expression expression = xr::Face::Expression::JawOpen;
        std::string bone{};
        math::Vec3 axis = math::Vec3::right();
        float angle = 0.0F;
        math::Vec3 offset{};
    };

    struct Settings {
        std::vector<Drive> drives{};

        // The bone that turns with the head of the person, none when empty, such as for an avatar whose body a tracked body moves.
        std::string head{};

        // The way that the avatar looks and the way up in its rest pose, in the space of the skeleton, which the head turns from.
        math::Vec3 forward{0.0F, 0.0F, 1.0F};
        math::Vec3 up = math::Vec3::up();

        // The confidence of a half of the face from which its expressions move their bones.
        float minConfidence = 0.0F;
    };

    // Throws `std::invalid_argument` for neither a drive nor a head, a drive whose axis has no direction or whose numbers are not finite, a forward and an up direction that are not finite or run along each other and a confidence outside 0 to 1.
    explicit TrackedFace3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `drives`, a list of `{expression, bone, axis, angle, offset}`, `head`, `forward`, `up` and `minConfidence` of a description.
    [[nodiscard]] static std::shared_ptr<TrackedFace3D> read(const core::JsonReader& description);

  private:
    // A drive on its bone, with its axis and its offset in the space of the parent of the bone at rest.
    struct Mapped {
        xr::Face::Expression expression = xr::Face::Expression::JawOpen;
        std::size_t bone = 0;
        math::Vec3 axis{};
        float angle = 0.0F;
        math::Vec3 offset{};
    };

    // The bone of the head with the rotation that takes a face that looks along negative z into the rest rotation of the bone.
    struct Head {
        std::size_t bone = 0;
        math::Quat offset{};
    };

    [[nodiscard]] static Drive readDrive(const core::JsonReader& description);
    [[nodiscard]] static std::size_t requireBone(const Skeleton3D& skeleton, const std::string& name);

    Settings settings;
    std::vector<Mapped> mapped;
    std::optional<Head> head;
};

} // namespace haylen::animation3d
