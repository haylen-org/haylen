#include "3d/physics/Joint3DBinding.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/Vehicle3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/Curve3DBinding.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedJoint3D> {
    static constexpr const char* kName = "haylen.Joint3D";
    using Storage = lua::physics3d::ScriptedJoint3D;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

using haylen::physics3d::Joint3D;

void Joint3DBinding::push(lua_State* L, int worldIndex, const Joint3D& joint) {
    const int owner = lua_absindex(L, worldIndex);
    lua::Userdata::emplace<ScriptedJoint3D>(L, ScriptedJoint3D{.world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, owner), .joint = joint});
    lua_pushvalue(L, owner);
    lua_setiuservalue(L, -2, 1);
}

Joint3D& Joint3DBinding::check(lua_State* L, int index) {
    ScriptedJoint3D& scripted = lua::Userdata::check<ScriptedJoint3D>(L, index);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the joint was destroyed.");
    }

    if (!scripted.joint.isValid()) {
        throw std::runtime_error("The 3D physics joint was destroyed.");
    }

    return scripted.joint;
}

Joint3D::Spring Joint3DBinding::readSpring(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kSpringFields});
    Joint3D::Spring spring;
    fields.read("mode", spring.mode);
    fields.read("frequency", spring.frequency);
    fields.read("stiffness", spring.stiffness);
    fields.read("damping", spring.damping);
    return spring;
}

Joint3D::Motor Joint3DBinding::readMotor(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kMotorFields});
    Joint3D::Motor motor;
    fields.read("state", motor.state);
    fields.read("targetVelocity", motor.targetVelocity);
    fields.read("targetPosition", motor.targetPosition);
    fields.read("maxForce", motor.maxForce);
    fields.read("maxTorque", motor.maxTorque);
    if (lua_getfield(L, table, "spring") != LUA_TNIL) {
        motor.spring = readSpring(L, -1);
    }

    lua_pop(L, 1);
    return motor;
}

Joint3D::AxisSettings Joint3DBinding::readAxis(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kAxisFields});
    Joint3D::AxisSettings axis;
    fields.read("mode", axis.mode);
    fields.read("lower", axis.lower);
    fields.read("upper", axis.upper);
    fields.read("friction", axis.friction);
    if (lua_getfield(L, table, "limitSpring") != LUA_TNIL) {
        axis.limitSpring = readSpring(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "motor") != LUA_TNIL) {
        axis.motor = readMotor(L, -1);
    }

    lua_pop(L, 1);
    return axis;
}

void Joint3DBinding::pushSpring(lua_State* L, const Joint3D::Spring& spring) {
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, spring.mode);
    lua_setfield(L, -2, "mode");
    lua::Stack::push(L, spring.frequency);
    lua_setfield(L, -2, "frequency");
    lua::Stack::push(L, spring.stiffness);
    lua_setfield(L, -2, "stiffness");
    lua::Stack::push(L, spring.damping);
    lua_setfield(L, -2, "damping");
}

void Joint3DBinding::pushMotor(lua_State* L, const Joint3D::Motor& motor) {
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, motor.state);
    lua_setfield(L, -2, "state");
    lua::Stack::push(L, motor.targetVelocity);
    lua_setfield(L, -2, "targetVelocity");
    lua::Stack::push(L, motor.targetPosition);
    lua_setfield(L, -2, "targetPosition");
    lua::Stack::push(L, motor.maxForce);
    lua_setfield(L, -2, "maxForce");
    lua::Stack::push(L, motor.maxTorque);
    lua_setfield(L, -2, "maxTorque");
    pushSpring(L, motor.spring);
    lua_setfield(L, -2, "spring");
}

void Joint3DBinding::pushAxis(lua_State* L, const Joint3D::AxisSettings& axis) {
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, axis.mode);
    lua_setfield(L, -2, "mode");
    lua::Stack::push(L, axis.lower);
    lua_setfield(L, -2, "lower");
    lua::Stack::push(L, axis.upper);
    lua_setfield(L, -2, "upper");
    pushSpring(L, axis.limitSpring);
    lua_setfield(L, -2, "limitSpring");
    lua::Stack::push(L, axis.friction);
    lua_setfield(L, -2, "friction");
    pushMotor(L, axis.motor);
    lua_setfield(L, -2, "motor");
}

Joint3D::MotorSlot Joint3DBinding::slotOf(Joint3D::Axis axis) noexcept {
    return static_cast<Joint3D::MotorSlot>(static_cast<std::size_t>(Joint3D::MotorSlot::X) + static_cast<std::size_t>(axis));
}

// The axes are a table keyed by the names of the axes, `x`, `y`, `z`, `rotationX`, `rotationY` and `rotationZ`, and the joints of a gear or a rack and pinion a list of two joints.
Joint3D::Options Joint3DBinding::readOptions(lua_State* L, int index) {
    Joint3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kOptionFields});
    fields.read("point", options.point);
    fields.read("secondPoint", options.secondPoint);
    fields.read("axis", options.axis);
    fields.read("normal", options.normal);
    fields.read("secondAxis", options.secondAxis);
    fields.read("lower", options.lower);
    fields.read("upper", options.upper);
    fields.read("friction", options.friction);
    fields.read("halfConeAngle", options.halfConeAngle);
    fields.read("planeHalfConeAngle", options.planeHalfConeAngle);
    fields.read("targetRotation", options.targetRotation);
    fields.read("targetAngularVelocity", options.targetAngularVelocity);
    fields.read("pathRotation", options.pathRotation);
    fields.read("pathFraction", options.pathFraction);
    fields.read("ratio", options.ratio);
    fields.read("fixedPoint", options.fixedPoint);
    fields.read("secondFixedPoint", options.secondFixedPoint);
    fields.read("priority", options.priority);
    fields.read("velocitySteps", options.velocitySteps);
    fields.read("positionSteps", options.positionSteps);
    fields.read("collideConnected", options.collideConnected);
    fields.read("enabled", options.enabled);
    fields.read("breakForce", options.breakForce);
    fields.read("breakTorque", options.breakTorque);
    if (lua_getfield(L, table, "limitSpring") != LUA_TNIL) {
        options.limitSpring = readSpring(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "motor") != LUA_TNIL) {
        options.motor = readMotor(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "swingMotor") != LUA_TNIL) {
        options.swingMotor = readMotor(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "path") != LUA_TNIL) {
        options.path = lua::Userdata::check<haylen::math::Spline3D>(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "joints") != LUA_TNIL) {
        lua::Table::requireType(L, "joints", LUA_TTABLE);
        for (std::size_t item = 0; item < options.joints.size(); ++item) {
            lua_rawgeti(L, -1, static_cast<lua_Integer>(item + 1));
            options.joints[item] = check(L, -1);
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "axes") != LUA_TNIL) {
        lua::Table::requireType(L, "axes", LUA_TTABLE);
        const int axes = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, axes) != 0) {
            const std::optional<Joint3D::Axis> axis = lua_type(L, -2) == LUA_TSTRING ? haylen::core::EnumNames<Joint3D::Axis>::fromName(lua_tostring(L, -2)) : std::nullopt;
            if (!axis) {
                throw std::runtime_error("The axes of a 3D joint are \"x\", \"y\", \"z\", \"rotationX\", \"rotationY\" and \"rotationZ\".");
            }

            options.axes[static_cast<std::size_t>(*axis)] = readAxis(L, -1);
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    return options;
}

int Joint3DBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedJoint3D>(L, 1).joint.isValid());
    return 1;
}

int Joint3DBinding::getType(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getType());
    return 1;
}

int Joint3DBinding::getFirst(lua_State* L) {
    const haylen::physics3d::Body3D first = check(L, 1).getFirst();
    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, first);
    return 1;
}

int Joint3DBinding::getSecond(lua_State* L) {
    const std::optional<haylen::physics3d::Body3D> second = check(L, 1).getSecond();
    if (!second) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, *second);
    return 1;
}

int Joint3DBinding::isEnabled(lua_State* L) {
    lua::Stack::push(L, check(L, 1).isEnabled());
    return 1;
}

int Joint3DBinding::setEnabled(lua_State* L) {
    check(L, 1).setEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Joint3DBinding::getPriority(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getPriority());
    return 1;
}

int Joint3DBinding::setPriority(lua_State* L) {
    check(L, 1).setPriority(lua::Stack::read<int>(L, 3));
    return 0;
}

int Joint3DBinding::getForce(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getLoad().force);
    return 1;
}

int Joint3DBinding::getTorque(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getLoad().torque);
    return 1;
}

int Joint3DBinding::getBreakForce(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getBreakForce());
    return 1;
}

int Joint3DBinding::setBreakForce(lua_State* L) {
    check(L, 1).setBreakForce(lua::Stack::read<std::optional<float>>(L, 3));
    return 0;
}

int Joint3DBinding::getBreakTorque(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getBreakTorque());
    return 1;
}

int Joint3DBinding::setBreakTorque(lua_State* L) {
    check(L, 1).setBreakTorque(lua::Stack::read<std::optional<float>>(L, 3));
    return 0;
}

int Joint3DBinding::getLower(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getLower());
    return 1;
}

int Joint3DBinding::getUpper(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getUpper());
    return 1;
}

// Changes both limits at once with `setLimits(lower, upper)`, so the lower one never passes the upper one between two writes.
int Joint3DBinding::setLimits(lua_State* L) {
    check(L, 1).setLimits(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int Joint3DBinding::getLimitSpring(lua_State* L) {
    pushSpring(L, check(L, 1).getLimitSpring());
    return 1;
}

int Joint3DBinding::setLimitSpring(lua_State* L) {
    Joint3D& joint = check(L, 1);
    joint.setLimitSpring(readSpring(L, 3));
    return 0;
}

int Joint3DBinding::getFriction(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getFriction());
    return 1;
}

int Joint3DBinding::setFriction(lua_State* L) {
    check(L, 1).setFriction(lua::Stack::read<float>(L, 3));
    return 0;
}

int Joint3DBinding::getHalfConeAngle(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getHalfConeAngle());
    return 1;
}

int Joint3DBinding::setHalfConeAngle(lua_State* L) {
    check(L, 1).setHalfConeAngle(lua::Stack::read<float>(L, 3));
    return 0;
}

int Joint3DBinding::getPlaneHalfConeAngle(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getPlaneHalfConeAngle());
    return 1;
}

int Joint3DBinding::setPlaneHalfConeAngle(lua_State* L) {
    check(L, 1).setPlaneHalfConeAngle(lua::Stack::read<float>(L, 3));
    return 0;
}

int Joint3DBinding::getRatio(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getRatio());
    return 1;
}

int Joint3DBinding::getAngle(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getAngle());
    return 1;
}

int Joint3DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getPosition());
    return 1;
}

int Joint3DBinding::getLength(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getLength());
    return 1;
}

int Joint3DBinding::getFraction(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getFraction());
    return 1;
}

int Joint3DBinding::getMotor(lua_State* L) {
    pushMotor(L, check(L, 1).getMotor());
    return 1;
}

int Joint3DBinding::setMotor(lua_State* L) {
    Joint3D& joint = check(L, 1);
    joint.setMotor(readMotor(L, 3));
    return 0;
}

int Joint3DBinding::getSwingMotor(lua_State* L) {
    pushMotor(L, check(L, 1).getMotor(Joint3D::MotorSlot::Swing));
    return 1;
}

int Joint3DBinding::setSwingMotor(lua_State* L) {
    Joint3D& joint = check(L, 1);
    joint.setMotor(readMotor(L, 3), Joint3D::MotorSlot::Swing);
    return 0;
}

int Joint3DBinding::getTargetRotation(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getTargetRotation());
    return 1;
}

int Joint3DBinding::setTargetRotation(lua_State* L) {
    check(L, 1).setTargetRotation(lua::Stack::read<haylen::math::Quat>(L, 3));
    return 0;
}

int Joint3DBinding::getTargetAngularVelocity(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getTargetAngularVelocity());
    return 1;
}

int Joint3DBinding::setTargetAngularVelocity(lua_State* L) {
    check(L, 1).setTargetAngularVelocity(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

// Returns the settings of an axis of a six degrees of freedom joint with `axis(name)`.
int Joint3DBinding::getAxis(lua_State* L) {
    const Joint3D& joint = check(L, 1);
    pushAxis(L, joint.getAxis(lua::Stack::read<Joint3D::Axis>(L, 2)));
    return 1;
}

// Changes an axis of a six degrees of freedom joint with `setAxis(name, {mode, lower, upper, limitSpring, friction, motor})`.
int Joint3DBinding::setAxis(lua_State* L) {
    Joint3D& joint = check(L, 1);
    joint.setAxis(lua::Stack::read<Joint3D::Axis>(L, 2), readAxis(L, 3));
    return 0;
}

int Joint3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedJoint3D>(L, 1).joint.destroy();
    return 0;
}

int Joint3DBinding::equal(lua_State* L) {
    const ScriptedJoint3D* lhs = lua::Userdata::test<ScriptedJoint3D>(L, 1);
    const ScriptedJoint3D* rhs = lua::Userdata::test<ScriptedJoint3D>(L, 2);
    lua_pushboolean(L, lhs != nullptr && rhs != nullptr && lhs->joint == rhs->joint ? 1 : 0);
    return 1;
}

// The object that C++ reaches by its properties is the joint, which keeps its world with it.
lua::RegisteredObjects::Object Joint3DBinding::findObject(lua_State* L, int index) {
    const auto scripted = std::make_shared<ScriptedJoint3D>(lua::Userdata::check<ScriptedJoint3D>(L, index));
    return {.type = &lua::Runtime::getEngine(L).getTypes().get<Joint3D>(), .pointer = std::shared_ptr<void>(scripted, &scripted->joint)};
}

HaylenInstance Joint3DBinding::readObject(lua_State* L, int index) {
    return {.type = lua::Runtime::getEngine(L).getTypes().get<Joint3D>().getId(), .pointer = &lua::Userdata::check<ScriptedJoint3D>(L, index).joint};
}

void Joint3DBinding::pushObject(lua_State* L, const void* object) {
    Vehicle3DBinding::pushJoint(L, *static_cast<const Joint3D*>(object));
}

void Joint3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedJoint3D>(L).function("setLimits", &lua::Binding::native<&setLimits>).function("axis", &lua::Binding::native<&getAxis>).function("setAxis", &lua::Binding::native<&setAxis>).function("destroy", &lua::Binding::native<&destroy>).property("valid", &lua::Binding::native<&isValid>).property("type", &lua::Binding::native<&getType>).property("first", &lua::Binding::native<&getFirst>).property("second", &lua::Binding::native<&getSecond>).property("enabled", &lua::Binding::native<&isEnabled>, &lua::Binding::native<&setEnabled>).property("priority", &lua::Binding::native<&getPriority>, &lua::Binding::native<&setPriority>).property("force", &lua::Binding::native<&getForce>).property("torque", &lua::Binding::native<&getTorque>).property("breakForce", &lua::Binding::native<&getBreakForce>, &lua::Binding::native<&setBreakForce>).property("breakTorque", &lua::Binding::native<&getBreakTorque>, &lua::Binding::native<&setBreakTorque>).property("lower", &lua::Binding::native<&getLower>).property("upper", &lua::Binding::native<&getUpper>).property("limitSpring", &lua::Binding::native<&getLimitSpring>, &lua::Binding::native<&setLimitSpring>).property("friction", &lua::Binding::native<&getFriction>, &lua::Binding::native<&setFriction>).property("halfConeAngle", &lua::Binding::native<&getHalfConeAngle>, &lua::Binding::native<&setHalfConeAngle>).property("planeHalfConeAngle", &lua::Binding::native<&getPlaneHalfConeAngle>, &lua::Binding::native<&setPlaneHalfConeAngle>).property("ratio", &lua::Binding::native<&getRatio>).property("angle", &lua::Binding::native<&getAngle>).property("position", &lua::Binding::native<&getPosition>).property("length", &lua::Binding::native<&getLength>).property("fraction", &lua::Binding::native<&getFraction>).property("motor", &lua::Binding::native<&getMotor>, &lua::Binding::native<&setMotor>).property("swingMotor", &lua::Binding::native<&getSwingMotor>, &lua::Binding::native<&setSwingMotor>).property("targetRotation", &lua::Binding::native<&getTargetRotation>, &lua::Binding::native<&setTargetRotation>).property("targetAngularVelocity", &lua::Binding::native<&getTargetAngularVelocity>, &lua::Binding::native<&setTargetAngularVelocity>).meta("__eq", &lua::Binding::native<&equal>).install();
    lua::RegisteredObjects::add<ScriptedJoint3D, Joint3D>(L, kAccess);
}

} // namespace haylen::lua::physics3d
