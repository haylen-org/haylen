#pragma once

#include <initializer_list>
#include <optional>
#include <string_view>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Checks the values of bodies, joints and worlds of 2D physics before they reach the simulation. Each check returns the value and throws `std::invalid_argument` with a sentence that says what to change.
class ValueValidator2D final {
  public:
    static float checkDamping(float value);
    static float checkContinuousThreshold(float value);
    static float checkSpeed(float value);

    // Throw unless a value of a body is finite, with a sentence that starts with what the value is, such as `gravity scale`.
    static float checkBody(std::string_view what, float value);
    static math::Vec2 checkBody(std::string_view what, math::Vec2 value);
    static const Body2D::Transform& checkTransform(const Body2D::Transform& value);
    static void checkPush(std::string_view what, math::Vec2 value, const std::optional<math::Vec2>& point);

    // Throw with the message unless every value is finite.
    static void checkFinite(std::initializer_list<float> values, const char* message);
    static float checkFinite(float value, const char* message);
    static math::Vec2 checkFinite(math::Vec2 value, const char* message);

    // Returns a control of a vehicle within the lowest value and 1.
    static float clampControl(float value, float lowest);

    // Throws with the message unless the value is positive and finite.
    static float checkPositive(float value, const char* message);

    // Throws with the message unless the value is finite and zero or more.
    static float checkNotNegative(float value, const char* message);

    // Throws when a chain of the shape, or of a child of a compound, would be a sensor.
    static void checkSensorChains(const CollisionShape2D* shape, bool sensor);
};

} // namespace haylen::physics2d
