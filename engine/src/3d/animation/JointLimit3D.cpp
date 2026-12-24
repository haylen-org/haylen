#include "haylen/3d/animation/JointLimit3D.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/core/JsonReader.hpp"
#include "haylen/math/AngleLimit.hpp"

namespace haylen::animation3d {

// The turn from the rest pose splits into a swing of the axis and a twist around it, and each part shrinks to its limit along its own arc.
math::Quat JointLimit3D::clamp(const math::Quat& local, const math::Quat& rest, math::Vec3 axis) const {
    const math::Quat turn = (rest.getInverse() * local).getNormalized();
    const math::Quat::SwingTwist parts = turn.getSwingTwist(axis);
    const math::Vec3 direction = axis.getNormalized();

    math::Quat swing = parts.swing;
    const float swingAngle = swing.getAngle();
    if (swingAngle > cone) {
        swing = math::Quat::slerp(math::Quat::identity(), swing, cone / swingAngle);
    }

    const float limitedTwist = std::clamp(turn.getTwistAngle(direction), minTwist, maxTwist);
    return (rest * swing * math::Quat::fromAxisAngle(direction, limitedTwist)).getNormalized();
}

JointLimit3D JointLimit3D::read(const core::JsonReader& description) {
    description.requireObject({"cone", "minTwist", "maxTwist"});
    constexpr float kHalfTurn = math::AngleLimit::halfTurn().getWritten();
    JointLimit3D limit;
    if (const std::optional<core::JsonReader> cone = description.find("cone")) {
        limit.cone = cone->readFloat(0.0F, kHalfTurn);
    }

    if (const std::optional<core::JsonReader> minimum = description.find("minTwist")) {
        limit.minTwist = minimum->readFloat(-kHalfTurn, kHalfTurn);
    }

    if (const std::optional<core::JsonReader> maximum = description.find("maxTwist")) {
        limit.maxTwist = maximum->readFloat(limit.minTwist, kHalfTurn);
    }

    if (limit.minTwist > limit.maxTwist) {
        description.at("minTwist").failBecause("lies above \"maxTwist\", while the twist of a joint turns from its minimum to its maximum.");
    }

    return limit;
}

} // namespace haylen::animation3d
