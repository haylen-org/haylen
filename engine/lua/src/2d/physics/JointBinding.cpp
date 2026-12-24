#include "2d/physics/JointBinding.hpp"

#include <memory>
#include <optional>
#include <stdexcept>

#include "2d/physics/BodyComponent2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics2d {

haylen::physics2d::Joint2D& JointBinding::check(lua_State* L) {
    ScriptedHandle<haylen::physics2d::Joint2D>& self = lua::Userdata::check<ScriptedHandle<haylen::physics2d::Joint2D>>(L, 1);

    if (self.world->isDestroyed()) {
        throw std::runtime_error("The physics world of the joint was destroyed.");
    }

    if (!self.handle.isValid()) {
        throw std::runtime_error("The physics joint was destroyed.");
    }

    return self.handle;
}

haylen::physics2d::Joint2D::Spring JointBinding::readSpring(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kSpringFields});
    haylen::physics2d::Joint2D::Spring spring;
    fields.read("frequency", spring.frequency);
    fields.read("damping", spring.damping);
    return spring;
}

haylen::physics2d::Joint2D::Motor JointBinding::readMotor(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kMotorFields});
    haylen::physics2d::Joint2D::Motor motor;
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

void JointBinding::pushSpring(lua_State* L, const haylen::physics2d::Joint2D::Spring& spring) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, spring.frequency);
    lua_setfield(L, -2, "frequency");
    lua::Stack::push(L, spring.damping);
    lua_setfield(L, -2, "damping");
}

void JointBinding::pushMotor(lua_State* L, const haylen::physics2d::Joint2D::Motor& motor) {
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

haylen::physics2d::Joint2D::Options JointBinding::readOptions(lua_State* L, int index) {
    haylen::physics2d::Joint2D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kOptionFields});
    fields.read("point", options.point);
    fields.read("secondPoint", options.secondPoint);
    fields.read("axis", options.axis);
    fields.read("lower", options.lower);
    fields.read("upper", options.upper);
    fields.read("restLength", options.restLength);
    fields.read("collideConnected", options.collideConnected);
    fields.read("breakForce", options.breakForce);
    fields.read("breakTorque", options.breakTorque);
    if (lua_getfield(L, table, "motor") != LUA_TNIL) {
        options.motor = readMotor(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "spring") != LUA_TNIL) {
        options.spring = readSpring(L, -1);
    }

    lua_pop(L, 1);
    return options;
}

int JointBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle<haylen::physics2d::Joint2D>>(L, 1).handle.isValid());
    return 1;
}

int JointBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedHandle<haylen::physics2d::Joint2D>>(L, 1).handle.destroy();
    return 0;
}

int JointBinding::getFirst(lua_State* L) {
    const haylen::physics2d::Body2D first = check(L).getFirst();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, first);
    return 1;
}

int JointBinding::getSecond(lua_State* L) {
    const std::optional<haylen::physics2d::Body2D> second = check(L).getSecond();
    if (!second) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, *second);
    return 1;
}

int JointBinding::equal(lua_State* L) {
    const auto* first = lua::Userdata::test<ScriptedHandle<haylen::physics2d::Joint2D>>(L, 1);
    const auto* second = lua::Userdata::test<ScriptedHandle<haylen::physics2d::Joint2D>>(L, 2);
    lua::Stack::push(L, first != nullptr && second != nullptr && first->handle == second->handle);
    return 1;
}

int JointBinding::getPoint(lua_State* L) {
    lua::Stack::push(L, check(L).getPoint());
    return 1;
}

int JointBinding::getSecondPoint(lua_State* L) {
    lua::Stack::push(L, check(L).getSecondPoint());
    return 1;
}

int JointBinding::getType(lua_State* L) {
    lua::Stack::push(L, check(L).getType());
    return 1;
}

int JointBinding::getForce(lua_State* L) {
    lua::Stack::push(L, check(L).getLoad().force);
    return 1;
}

int JointBinding::getTorque(lua_State* L) {
    lua::Stack::push(L, check(L).getLoad().torque);
    return 1;
}

int JointBinding::getLinearSeparation(lua_State* L) {
    lua::Stack::push(L, check(L).getLinearSeparation());
    return 1;
}

int JointBinding::getAngularSeparation(lua_State* L) {
    lua::Stack::push(L, check(L).getAngularSeparation());
    return 1;
}

int JointBinding::getConstraintSpring(lua_State* L) {
    pushSpring(L, check(L).getConstraintSpring());
    return 1;
}

int JointBinding::setConstraintSpring(lua_State* L) {
    haylen::physics2d::Joint2D& joint = check(L);
    joint.setConstraintSpring(readSpring(L, 3));
    return 0;
}

int JointBinding::getBreakForce(lua_State* L) {
    lua::Stack::push(L, check(L).getBreakForce());
    return 1;
}

int JointBinding::setBreakForce(lua_State* L) {
    check(L).setBreakForce(lua::Stack::read<std::optional<float>>(L, 3));
    return 0;
}

int JointBinding::getBreakTorque(lua_State* L) {
    lua::Stack::push(L, check(L).getBreakTorque());
    return 1;
}

int JointBinding::setBreakTorque(lua_State* L) {
    check(L).setBreakTorque(lua::Stack::read<std::optional<float>>(L, 3));
    return 0;
}

int JointBinding::getTarget(lua_State* L) {
    lua::Stack::push(L, check(L).getTarget());
    return 1;
}

int JointBinding::setTarget(lua_State* L) {
    check(L).setTarget(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int JointBinding::getAngle(lua_State* L) {
    lua::Stack::push(L, check(L).getAngle());
    return 1;
}

int JointBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition());
    return 1;
}

int JointBinding::getLength(lua_State* L) {
    lua::Stack::push(L, check(L).getLength());
    return 1;
}

int JointBinding::getLower(lua_State* L) {
    lua::Stack::push(L, check(L).getLower());
    return 1;
}

int JointBinding::getUpper(lua_State* L) {
    lua::Stack::push(L, check(L).getUpper());
    return 1;
}

// Changes both limits at once with `setLimits(lower, upper)`, so the lower one never passes the upper one between two writes.
int JointBinding::setLimits(lua_State* L) {
    check(L).setLimits(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int JointBinding::getMotor(lua_State* L) {
    pushMotor(L, check(L).getMotor());
    return 1;
}

int JointBinding::setMotor(lua_State* L) {
    haylen::physics2d::Joint2D& joint = check(L);
    joint.setMotor(readMotor(L, 3));
    return 0;
}

int JointBinding::getMotorForce(lua_State* L) {
    lua::Stack::push(L, check(L).getMotorForce());
    return 1;
}

int JointBinding::getMotorTorque(lua_State* L) {
    lua::Stack::push(L, check(L).getMotorTorque());
    return 1;
}

int JointBinding::getSpring(lua_State* L) {
    pushSpring(L, check(L).getSpring());
    return 1;
}

int JointBinding::setSpring(lua_State* L) {
    haylen::physics2d::Joint2D& joint = check(L);
    joint.setSpring(readSpring(L, 3));
    return 0;
}

int JointBinding::getRestLength(lua_State* L) {
    lua::Stack::push(L, check(L).getRestLength());
    return 1;
}

int JointBinding::setRestLength(lua_State* L) {
    check(L).setRestLength(lua::Stack::read<float>(L, 3));
    return 0;
}

int JointBinding::getLinearOffset(lua_State* L) {
    lua::Stack::push(L, check(L).getLinearOffset());
    return 1;
}

int JointBinding::setLinearOffset(lua_State* L) {
    check(L).setLinearOffset(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int JointBinding::getAngularOffset(lua_State* L) {
    lua::Stack::push(L, check(L).getAngularOffset());
    return 1;
}

int JointBinding::setAngularOffset(lua_State* L) {
    check(L).setAngularOffset(lua::Stack::read<float>(L, 3));
    return 0;
}

// The object that C++ reaches by its properties is the joint, which keeps its world with it.
lua::RegisteredObjects::Object JointBinding::findObject(lua_State* L, int index) {
    const auto scripted = std::make_shared<ScriptedHandle<haylen::physics2d::Joint2D>>(lua::Userdata::check<ScriptedHandle<haylen::physics2d::Joint2D>>(L, index));
    return {.type = &lua::Runtime::getEngine(L).getTypes().get<haylen::physics2d::Joint2D>(), .pointer = std::shared_ptr<void>(scripted, &scripted->handle)};
}

HaylenInstance JointBinding::readObject(lua_State* L, int index) {
    return {.type = lua::Runtime::getEngine(L).getTypes().get<haylen::physics2d::Joint2D>().getId(), .pointer = &lua::Userdata::check<ScriptedHandle<haylen::physics2d::Joint2D>>(L, index).handle};
}

void JointBinding::pushObject(lua_State* L, const void* object) {
    BodyComponent2DBinding::pushHandle(L, *static_cast<const haylen::physics2d::Joint2D*>(object));
}

void JointBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedHandle<haylen::physics2d::Joint2D>>(L).function("setLimits", &lua::Binding::native<&setLimits>).function("destroy", &lua::Binding::native<&destroy>).property("valid", &lua::Binding::native<&isValid>).property("type", &lua::Binding::native<&getType>).property("first", &lua::Binding::native<&getFirst>).property("second", &lua::Binding::native<&getSecond>).property("point", &lua::Binding::native<&getPoint>).property("secondPoint", &lua::Binding::native<&getSecondPoint>).property("force", &lua::Binding::native<&getForce>).property("torque", &lua::Binding::native<&getTorque>).property("linearSeparation", &lua::Binding::native<&getLinearSeparation>).property("angularSeparation", &lua::Binding::native<&getAngularSeparation>).property("constraintSpring", &lua::Binding::native<&getConstraintSpring>, &lua::Binding::native<&setConstraintSpring>).property("breakForce", &lua::Binding::native<&getBreakForce>, &lua::Binding::native<&setBreakForce>).property("breakTorque", &lua::Binding::native<&getBreakTorque>, &lua::Binding::native<&setBreakTorque>).property("target", &lua::Binding::native<&getTarget>, &lua::Binding::native<&setTarget>).property("angle", &lua::Binding::native<&getAngle>).property("position", &lua::Binding::native<&getPosition>).property("length", &lua::Binding::native<&getLength>).property("lower", &lua::Binding::native<&getLower>).property("upper", &lua::Binding::native<&getUpper>).property("motor", &lua::Binding::native<&getMotor>, &lua::Binding::native<&setMotor>).property("motorForce", &lua::Binding::native<&getMotorForce>).property("motorTorque", &lua::Binding::native<&getMotorTorque>).property("spring", &lua::Binding::native<&getSpring>, &lua::Binding::native<&setSpring>).property("restLength", &lua::Binding::native<&getRestLength>, &lua::Binding::native<&setRestLength>).property("linearOffset", &lua::Binding::native<&getLinearOffset>, &lua::Binding::native<&setLinearOffset>).property("angularOffset", &lua::Binding::native<&getAngularOffset>, &lua::Binding::native<&setAngularOffset>).meta("__eq", &lua::Binding::native<&equal>).install();
    lua::RegisteredObjects::add<ScriptedHandle<haylen::physics2d::Joint2D>, haylen::physics2d::Joint2D>(L, kAccess);
}

} // namespace haylen::lua::physics2d
