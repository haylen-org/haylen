#pragma once

#include <optional>

#include "haylen/2d/physics/Joint2D.hpp"

namespace haylen::physics2d {

// Checks the options and the settings of 2D joints before they reach the simulation, and throws `std::invalid_argument` with a sentence that says what to change.
class JointValidator2D final {
  public:
    // The limits of a hinge stay within this many radians of zero, short of the half turn where its angle wraps.
    static const float kHingeLimit;

    // The shortest rest length of a distance joint, in meters.
    static constexpr float kMinRestLength = 0.005F;

    // Returns the options of a joint of the type, to the world without a second body, with the rest length of a distance joint filled in from its points when the options give none.
    [[nodiscard]] static Joint2D::Options check(Joint2D::Type type, const Joint2D::Options& options, bool toWorld, float pixelsPerMeter);

    static void checkLimits(Joint2D::Type type, float lower, float upper);
    static void checkMotor(Joint2D::Type type, const Joint2D::Motor& value);
    static void checkSpring(const Joint2D::Spring& value);
    static void checkFriction(float value);
    static void checkConstraintSpring(const Joint2D::Spring& value);
    static void checkRestLength(float value, float pixelsPerMeter);
    static void checkBreakLimit(std::optional<float> value);
};

} // namespace haylen::physics2d
