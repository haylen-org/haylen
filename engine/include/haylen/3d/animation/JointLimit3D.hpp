#pragma once

#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// How far a joint turns from its rest pose, in radians: the swing of its axis within a cone, and the twist around its axis within a range, as a shoulder swings within a cone and twists less, or a knee bends one way alone. The axis is in the space of the bone, which is the direction toward its first child by default.
struct JointLimit3D {
    float cone = math::Math::kPi;
    float minTwist = -math::Math::kPi;
    float maxTwist = math::Math::kPi;

    // Clamps the local rotation of a bone whose rest rotation and axis are given, and returns the rotation within the limit.
    [[nodiscard]] math::Quat clamp(const math::Quat& local, const math::Quat& rest, math::Vec3 axis) const;

    // Reads a limit from a description with the keys `cone`, `minTwist` and `maxTwist`, each optional. Throws `std::invalid_argument` for a cone outside 0 to pi, or a range of twist whose minimum lies above its maximum or outside minus pi to pi.
    [[nodiscard]] static JointLimit3D read(const core::JsonReader& description);
};

} // namespace haylen::animation3d
