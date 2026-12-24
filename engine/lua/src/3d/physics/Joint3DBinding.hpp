#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "3d/physics/ScriptedJoint3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/lua/RegisteredObjects.hpp"

namespace haylen::lua::physics3d {

// Installs the `Joint3D` class of `haylen.physics3d` and reads the options that `world:addJoint` takes, whose springs, motors and axes are tables.
class Joint3DBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a joint of the Lua world object at `worldIndex`.
    static void push(lua_State* L, int worldIndex, const haylen::physics3d::Joint3D& joint);

    [[nodiscard]] static haylen::physics3d::Joint3D::Options readOptions(lua_State* L, int index);

  private:
    [[nodiscard]] static lua::RegisteredObjects::Object findObject(lua_State* L, int index);
    [[nodiscard]] static HaylenInstance readObject(lua_State* L, int index);
    static void pushObject(lua_State* L, const void* object);

    static constexpr lua::RegisteredObjects::Access kAccess{.find = &findObject, .read = &readObject, .push = &pushObject};
    static constexpr std::array<std::string_view, 30> kOptionFields{"point", "secondPoint", "axis", "normal", "secondAxis", "lower", "upper", "limitSpring", "friction", "halfConeAngle", "planeHalfConeAngle", "motor", "swingMotor", "targetRotation", "targetAngularVelocity", "axes", "path", "pathRotation", "pathFraction", "ratio", "joints", "fixedPoint", "secondFixedPoint", "priority", "velocitySteps", "positionSteps", "collideConnected", "enabled", "breakForce", "breakTorque"};
    static constexpr std::array<std::string_view, 4> kSpringFields{"mode", "frequency", "stiffness", "damping"};
    static constexpr std::array<std::string_view, 6> kMotorFields{"state", "targetVelocity", "targetPosition", "maxForce", "maxTorque", "spring"};
    static constexpr std::array<std::string_view, 6> kAxisFields{"mode", "lower", "upper", "limitSpring", "friction", "motor"};

    [[nodiscard]] static haylen::physics3d::Joint3D& check(lua_State* L, int index);
    [[nodiscard]] static haylen::physics3d::Joint3D::Spring readSpring(lua_State* L, int index);
    [[nodiscard]] static haylen::physics3d::Joint3D::Motor readMotor(lua_State* L, int index);
    [[nodiscard]] static haylen::physics3d::Joint3D::AxisSettings readAxis(lua_State* L, int index);
    static void pushSpring(lua_State* L, const haylen::physics3d::Joint3D::Spring& spring);
    static void pushMotor(lua_State* L, const haylen::physics3d::Joint3D::Motor& motor);
    static void pushAxis(lua_State* L, const haylen::physics3d::Joint3D::AxisSettings& axis);

    // The motor slot that the axis of a six degrees of freedom joint drives.
    [[nodiscard]] static haylen::physics3d::Joint3D::MotorSlot slotOf(haylen::physics3d::Joint3D::Axis axis) noexcept;

    static int isValid(lua_State* L);
    static int getType(lua_State* L);
    static int getFirst(lua_State* L);
    static int getSecond(lua_State* L);
    static int isEnabled(lua_State* L);
    static int setEnabled(lua_State* L);
    static int getPriority(lua_State* L);
    static int setPriority(lua_State* L);
    static int getForce(lua_State* L);
    static int getTorque(lua_State* L);
    static int getBreakForce(lua_State* L);
    static int setBreakForce(lua_State* L);
    static int getBreakTorque(lua_State* L);
    static int setBreakTorque(lua_State* L);
    static int getLower(lua_State* L);
    static int getUpper(lua_State* L);
    static int setLimits(lua_State* L);
    static int getLimitSpring(lua_State* L);
    static int setLimitSpring(lua_State* L);
    static int getFriction(lua_State* L);
    static int setFriction(lua_State* L);
    static int getHalfConeAngle(lua_State* L);
    static int setHalfConeAngle(lua_State* L);
    static int getPlaneHalfConeAngle(lua_State* L);
    static int setPlaneHalfConeAngle(lua_State* L);
    static int getRatio(lua_State* L);
    static int getAngle(lua_State* L);
    static int getPosition(lua_State* L);
    static int getLength(lua_State* L);
    static int getFraction(lua_State* L);
    static int getMotor(lua_State* L);
    static int setMotor(lua_State* L);
    static int getSwingMotor(lua_State* L);
    static int setSwingMotor(lua_State* L);
    static int getTargetRotation(lua_State* L);
    static int setTargetRotation(lua_State* L);
    static int getTargetAngularVelocity(lua_State* L);
    static int setTargetAngularVelocity(lua_State* L);
    static int getAxis(lua_State* L);
    static int setAxis(lua_State* L);
    static int destroy(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::physics3d
