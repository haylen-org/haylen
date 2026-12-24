#pragma once

#include <array>
#include <string_view>

#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/lua/RegisteredObjects.hpp"

struct lua_State;

namespace haylen::lua::physics2d {
// Installs the `Joint2D` class of `haylen.physics2d`, whose properties read and change every setting a joint has at creation and read what it does while it runs, and reads the options of `world:addJoint`.
class JointBinding final {
  public:
    static void install(lua_State* L);

    // Reads `{point, secondPoint, axis, lower, upper, motor, spring, restLength, collideConnected, breakForce, breakTorque}`, where `nil` gives the defaults.
    [[nodiscard]] static haylen::physics2d::Joint2D::Options readOptions(lua_State* L, int index);

  private:
    [[nodiscard]] static lua::RegisteredObjects::Object findObject(lua_State* L, int index);
    [[nodiscard]] static HaylenInstance readObject(lua_State* L, int index);
    static void pushObject(lua_State* L, const void* object);

    static constexpr lua::RegisteredObjects::Access kAccess{.find = &findObject, .read = &readObject, .push = &pushObject};
    static constexpr std::array<std::string_view, 11> kOptionFields{"point", "secondPoint", "axis", "lower", "upper", "motor", "spring", "restLength", "collideConnected", "breakForce", "breakTorque"};
    static constexpr std::array<std::string_view, 2> kSpringFields{"frequency", "damping"};
    static constexpr std::array<std::string_view, 6> kMotorFields{"state", "targetVelocity", "targetPosition", "maxForce", "maxTorque", "spring"};

    [[nodiscard]] static haylen::physics2d::Joint2D& check(lua_State* L);
    [[nodiscard]] static haylen::physics2d::Joint2D::Spring readSpring(lua_State* L, int index);
    [[nodiscard]] static haylen::physics2d::Joint2D::Motor readMotor(lua_State* L, int index);
    static void pushSpring(lua_State* L, const haylen::physics2d::Joint2D::Spring& spring);
    static void pushMotor(lua_State* L, const haylen::physics2d::Joint2D::Motor& motor);

    static int isValid(lua_State* L);
    static int destroy(lua_State* L);
    static int getFirst(lua_State* L);
    static int getSecond(lua_State* L);
    static int getPoint(lua_State* L);
    static int getSecondPoint(lua_State* L);
    static int equal(lua_State* L);
    static int getType(lua_State* L);
    static int getForce(lua_State* L);
    static int getTorque(lua_State* L);
    static int getLinearSeparation(lua_State* L);
    static int getAngularSeparation(lua_State* L);
    static int getConstraintSpring(lua_State* L);
    static int setConstraintSpring(lua_State* L);
    static int getBreakForce(lua_State* L);
    static int setBreakForce(lua_State* L);
    static int getBreakTorque(lua_State* L);
    static int setBreakTorque(lua_State* L);
    static int getTarget(lua_State* L);
    static int setTarget(lua_State* L);
    static int getAngle(lua_State* L);
    static int getPosition(lua_State* L);
    static int getLength(lua_State* L);
    static int getLower(lua_State* L);
    static int getUpper(lua_State* L);
    static int setLimits(lua_State* L);
    static int getMotor(lua_State* L);
    static int setMotor(lua_State* L);
    static int getMotorForce(lua_State* L);
    static int getMotorTorque(lua_State* L);
    static int getSpring(lua_State* L);
    static int setSpring(lua_State* L);
    static int getRestLength(lua_State* L);
    static int setRestLength(lua_State* L);
    static int getLinearOffset(lua_State* L);
    static int setLinearOffset(lua_State* L);
    static int getAngularOffset(lua_State* L);
    static int setAngularOffset(lua_State* L);
};

} // namespace haylen::lua::physics2d
