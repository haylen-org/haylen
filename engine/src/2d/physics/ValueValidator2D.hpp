#pragma once

#include "haylen/2d/physics/CollisionShape2D.hpp"

namespace haylen::physics2d {

// Checks the values of bodies, joints and worlds of 2D physics before they reach the simulation. Each check returns the value and throws `std::invalid_argument` with a sentence that says what to change.
class ValueValidator2D final {
  public:
    static float checkDamping(float value);
    static float checkContinuousThreshold(float value);
    static float checkSpeed(float value);

    // Throws with the message unless the value is positive and finite.
    static float checkPositive(float value, const char* message);

    // Throws with the message unless the value is finite and zero or more.
    static float checkNotNegative(float value, const char* message);

    // Throws when a chain of the shape, or of a child of a compound, would be a sensor.
    static void checkSensorChains(const CollisionShape2D* shape, bool sensor);
};

} // namespace haylen::physics2d
