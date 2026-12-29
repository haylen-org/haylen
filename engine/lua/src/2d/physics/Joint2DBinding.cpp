#include "2d/physics/Joint2DBinding.hpp"

#include <optional>
#include <stdexcept>

#include "2d/physics/HandleObjects2D.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics2d {

haylen::physics2d::Joint2D& Joint2DBinding::check(lua_State* L) {
    ScriptedHandle2D<haylen::physics2d::Joint2D>& self = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Joint2D>>(L, 1);

    if (self.world->isDestroyed()) {
        throw std::runtime_error("The physics world of the joint was destroyed.");
    }

    if (!self.handle.isValid()) {
        throw std::runtime_error("The physics joint was destroyed.");
    }

    return self.handle;
}

haylen::physics2d::Joint2D::Spring Joint2DBinding::readSpring(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kSpringFields});
    haylen::physics2d::Joint2D::Spring spring;
    fields.read("frequency", spring.frequency);
    fields.read("damping", spring.damping);
    return spring;
}

haylen::physics2d::Joint2D::Motor Joint2DBinding::readMotor(lua_State* L, int index) {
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

void Joint2DBinding::pushSpring(lua_State* L, const haylen::physics2d::Joint2D::Spring& spring) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, spring.frequency);
    lua_setfield(L, -2, "frequency");
    lua::Stack::push(L, spring.damping);
    lua_setfield(L, -2, "damping");
}

void Joint2DBinding::pushMotor(lua_State* L, const haylen::physics2d::Joint2D::Motor& motor) {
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

haylen::physics2d::Joint2D::Options Joint2DBinding::readOptions(lua_State* L, int index) {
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
    fields.read("friction", options.friction);
    fields.read("restLength", options.restLength);
    fields.read("collideConnected", options.collideConnected);
    fields.read("enabled", options.enabled);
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

int Joint2DBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Joint2D>>(L, 1).handle.isValid());
    return 1;
}

int Joint2DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Joint2D>>(L, 1).handle.destroy();
    return 0;
}

int Joint2DBinding::getFirst(lua_State* L) {
    const haylen::physics2d::Body2D first = check(L).getFirst();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, first);
    return 1;
}

int Joint2DBinding::getSecond(lua_State* L) {
    const std::optional<haylen::physics2d::Body2D> second = check(L).getSecond();
    if (!second) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, *second);
    return 1;
}

int Joint2DBinding::getPoint(lua_State* L) {
    lua::Stack::push(L, check(L).getPoint());
    return 1;
}

int Joint2DBinding::isEnabled(lua_State* L) {
    lua::Stack::push(L, check(L).isEnabled());
    return 1;
}

int Joint2DBinding::setEnabled(lua_State* L) {
    check(L).setEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Joint2DBinding::getSecondPoint(lua_State* L) {
    lua::Stack::push(L, check(L).getSecondPoint());
    return 1;
}

int Joint2DBinding::getType(lua_State* L) {
    lua::Stack::push(L, check(L).getType());
    return 1;
}

int Joint2DBinding::getForce(lua_State* L) {
    lua::Stack::push(L, check(L).getLoad().force);
    return 1;
}

int Joint2DBinding::getTorque(lua_State* L) {
    lua::Stack::push(L, check(L).getLoad().torque);
    return 1;
}

int Joint2DBinding::getLinearSeparation(lua_State* L) {
    lua::Stack::push(L, check(L).getLinearSeparation());
    return 1;
}

int Joint2DBinding::getAngularSeparation(lua_State* L) {
    lua::Stack::push(L, check(L).getAngularSeparation());
    return 1;
}

int Joint2DBinding::getConstraintSpring(lua_State* L) {
    pushSpring(L, check(L).getConstraintSpring());
    return 1;
}

int Joint2DBinding::setConstraintSpring(lua_State* L) {
    haylen::physics2d::Joint2D& joint = check(L);
    joint.setConstraintSpring(readSpring(L, 3));
    return 0;
}

int Joint2DBinding::getBreakForce(lua_State* L) {
    lua::Stack::push(L, check(L).getBreakForce());
    return 1;
}

int Joint2DBinding::setBreakForce(lua_State* L) {
    check(L).setBreakForce(lua::Stack::read<std::optional<float>>(L, 3));
    return 0;
}

int Joint2DBinding::getBreakTorque(lua_State* L) {
    lua::Stack::push(L, check(L).getBreakTorque());
    return 1;
}

int Joint2DBinding::setBreakTorque(lua_State* L) {
    check(L).setBreakTorque(lua::Stack::read<std::optional<float>>(L, 3));
    return 0;
}

int Joint2DBinding::getTarget(lua_State* L) {
    lua::Stack::push(L, check(L).getTarget());
    return 1;
}

int Joint2DBinding::setTarget(lua_State* L) {
    check(L).setTarget(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Joint2DBinding::getAngle(lua_State* L) {
    lua::Stack::push(L, check(L).getAngle());
    return 1;
}

int Joint2DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition());
    return 1;
}

int Joint2DBinding::getLength(lua_State* L) {
    lua::Stack::push(L, check(L).getLength());
    return 1;
}

int Joint2DBinding::getLower(lua_State* L) {
    lua::Stack::push(L, check(L).getLower());
    return 1;
}

int Joint2DBinding::getUpper(lua_State* L) {
    lua::Stack::push(L, check(L).getUpper());
    return 1;
}

// Changes both limits at once with `setLimits(lower, upper)`, so the lower one never passes the upper one between two writes.
int Joint2DBinding::setLimits(lua_State* L) {
    check(L).setLimits(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int Joint2DBinding::getMotor(lua_State* L) {
    pushMotor(L, check(L).getMotor());
    return 1;
}

int Joint2DBinding::setMotor(lua_State* L) {
    haylen::physics2d::Joint2D& joint = check(L);
    joint.setMotor(readMotor(L, 3));
    return 0;
}

int Joint2DBinding::getMotorForce(lua_State* L) {
    lua::Stack::push(L, check(L).getMotorForce());
    return 1;
}

int Joint2DBinding::getMotorTorque(lua_State* L) {
    lua::Stack::push(L, check(L).getMotorTorque());
    return 1;
}

int Joint2DBinding::getSpring(lua_State* L) {
    pushSpring(L, check(L).getSpring());
    return 1;
}

int Joint2DBinding::setSpring(lua_State* L) {
    haylen::physics2d::Joint2D& joint = check(L);
    joint.setSpring(readSpring(L, 3));
    return 0;
}

int Joint2DBinding::getFriction(lua_State* L) {
    lua::Stack::push(L, check(L).getFriction());
    return 1;
}

int Joint2DBinding::setFriction(lua_State* L) {
    check(L).setFriction(lua::Stack::read<float>(L, 3));
    return 0;
}

int Joint2DBinding::getRestLength(lua_State* L) {
    lua::Stack::push(L, check(L).getRestLength());
    return 1;
}

int Joint2DBinding::setRestLength(lua_State* L) {
    check(L).setRestLength(lua::Stack::read<float>(L, 3));
    return 0;
}

int Joint2DBinding::getLinearOffset(lua_State* L) {
    lua::Stack::push(L, check(L).getLinearOffset());
    return 1;
}

int Joint2DBinding::setLinearOffset(lua_State* L) {
    check(L).setLinearOffset(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Joint2DBinding::getAngularOffset(lua_State* L) {
    lua::Stack::push(L, check(L).getAngularOffset());
    return 1;
}

int Joint2DBinding::setAngularOffset(lua_State* L) {
    check(L).setAngularOffset(lua::Stack::read<float>(L, 3));
    return 0;
}

void Joint2DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedHandle2D<haylen::physics2d::Joint2D>>(L).function("setLimits", &lua::Binding::native<&setLimits>).function("destroy", &lua::Binding::native<&destroy>).property("valid", &lua::Binding::native<&isValid>).property("type", &lua::Binding::native<&getType>).property("first", &lua::Binding::native<&getFirst>).property("second", &lua::Binding::native<&getSecond>).property("enabled", &lua::Binding::native<&isEnabled>, &lua::Binding::native<&setEnabled>).property("point", &lua::Binding::native<&getPoint>).property("secondPoint", &lua::Binding::native<&getSecondPoint>).property("force", &lua::Binding::native<&getForce>).property("torque", &lua::Binding::native<&getTorque>).property("linearSeparation", &lua::Binding::native<&getLinearSeparation>).property("angularSeparation", &lua::Binding::native<&getAngularSeparation>).property("constraintSpring", &lua::Binding::native<&getConstraintSpring>, &lua::Binding::native<&setConstraintSpring>).property("breakForce", &lua::Binding::native<&getBreakForce>, &lua::Binding::native<&setBreakForce>).property("breakTorque", &lua::Binding::native<&getBreakTorque>, &lua::Binding::native<&setBreakTorque>).property("target", &lua::Binding::native<&getTarget>, &lua::Binding::native<&setTarget>).property("angle", &lua::Binding::native<&getAngle>).property("position", &lua::Binding::native<&getPosition>).property("length", &lua::Binding::native<&getLength>).property("lower", &lua::Binding::native<&getLower>).property("upper", &lua::Binding::native<&getUpper>).property("motor", &lua::Binding::native<&getMotor>, &lua::Binding::native<&setMotor>).property("motorForce", &lua::Binding::native<&getMotorForce>).property("motorTorque", &lua::Binding::native<&getMotorTorque>).property("spring", &lua::Binding::native<&getSpring>, &lua::Binding::native<&setSpring>).property("friction", &lua::Binding::native<&getFriction>, &lua::Binding::native<&setFriction>).property("restLength", &lua::Binding::native<&getRestLength>, &lua::Binding::native<&setRestLength>).property("linearOffset", &lua::Binding::native<&getLinearOffset>, &lua::Binding::native<&setLinearOffset>).property("angularOffset", &lua::Binding::native<&getAngularOffset>, &lua::Binding::native<&setAngularOffset>).meta("__eq", &lua::Binding::native<&HandleObjects2D<haylen::physics2d::Joint2D>::equal>).install();
    HandleObjects2D<haylen::physics2d::Joint2D>::add(L);
}

} // namespace haylen::lua::physics2d
