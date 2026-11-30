#include "3d/physics/WheeledVehicle3DBinding.hpp"

#include <memory>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/VehicleParts3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

WheeledVehicle3DBinding::Vehicle& WheeledVehicle3DBinding::check(lua_State* L) {
    ScriptedVehicle& scripted = lua::Userdata::check<ScriptedVehicle>(L, 1);
    if (scripted.world->isDestroyed()) {
        luaL_error(L, "The 3D physics world of the vehicle was destroyed.");
    }

    if (!scripted.helper.isValid()) {
        luaL_error(L, "The 3D vehicle was destroyed.");
    }

    return scripted.helper;
}

void WheeledVehicle3DBinding::readWheels(lua_State* L, int index, Vehicle::Options& options) {
    if (lua_getfield(L, index, "wheels") == LUA_TNIL) {
        luaL_error(L, "A 3D vehicle needs the option \"wheels\", a list of wheel tables such as {position = {0.8, -0.2, -1.4}}.");
    }

    lua::Table::requireType(L, "wheels", LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "wheels", item, LUA_TTABLE);
        lua::Table::checkFields(L, -1, {kWheelFields});
        Vehicle::Wheel wheel;
        lua::Table::readField(L, -1, "position", wheel.position);
        lua::Table::readField(L, -1, "suspensionDirection", wheel.suspensionDirection);
        lua::Table::readField(L, -1, "steeringAxis", wheel.steeringAxis);
        lua::Table::readField(L, -1, "up", wheel.up);
        lua::Table::readField(L, -1, "forward", wheel.forward);
        lua::Table::readField(L, -1, "suspensionMinLength", wheel.suspensionMinLength);
        lua::Table::readField(L, -1, "suspensionMaxLength", wheel.suspensionMaxLength);
        lua::Table::readField(L, -1, "suspensionFrequency", wheel.suspensionFrequency);
        lua::Table::readField(L, -1, "suspensionDamping", wheel.suspensionDamping);
        lua::Table::readField(L, -1, "radius", wheel.radius);
        lua::Table::readField(L, -1, "width", wheel.width);
        lua::Table::readField(L, -1, "maxSteerAngle", wheel.maxSteerAngle);
        lua::Table::readField(L, -1, "maxBrakeTorque", wheel.maxBrakeTorque);
        lua::Table::readField(L, -1, "maxHandBrakeTorque", wheel.maxHandBrakeTorque);
        options.wheels.push_back(wheel);
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

void WheeledVehicle3DBinding::readDifferentials(lua_State* L, int index, Vehicle::Options& options) {
    if (lua_getfield(L, index, "differentials") != LUA_TNIL) {
        lua::Table::requireType(L, "differentials", LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, -1, item);
            lua::Table::requireItemType(L, "differentials", item, LUA_TTABLE);
            lua::Table::checkFields(L, -1, {kDifferentialFields});
            Vehicle::Differential differential;
            VehicleParts3DBinding::readWheelIndex(L, -1, "leftWheel", differential.leftWheel);
            VehicleParts3DBinding::readWheelIndex(L, -1, "rightWheel", differential.rightWheel);
            lua::Table::readField(L, -1, "ratio", differential.ratio);
            lua::Table::readField(L, -1, "leftRightSplit", differential.leftRightSplit);
            lua::Table::readField(L, -1, "limitedSlipRatio", differential.limitedSlipRatio);
            lua::Table::readField(L, -1, "engineTorqueRatio", differential.engineTorqueRatio);
            options.differentials.push_back(differential);
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
}

void WheeledVehicle3DBinding::readAntiRollBars(lua_State* L, int index, Vehicle::Options& options) {
    if (lua_getfield(L, index, "antiRollBars") != LUA_TNIL) {
        lua::Table::requireType(L, "antiRollBars", LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, -1, item);
            lua::Table::requireItemType(L, "antiRollBars", item, LUA_TTABLE);
            lua::Table::checkFields(L, -1, {kAntiRollBarFields});
            Vehicle::AntiRollBar bar;
            VehicleParts3DBinding::readWheelIndex(L, -1, "leftWheel", bar.leftWheel);
            VehicleParts3DBinding::readWheelIndex(L, -1, "rightWheel", bar.rightWheel);
            lua::Table::readField(L, -1, "stiffness", bar.stiffness);
            options.antiRollBars.push_back(bar);
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
}

void WheeledVehicle3DBinding::readLean(lua_State* L, int index, Vehicle::Options& options) {
    if (lua_getfield(L, index, "lean") != LUA_TNIL) {
        lua::Table::requireType(L, "lean", LUA_TTABLE);
        lua::Table::checkFields(L, -1, {kLeanFields});
        Vehicle::Lean lean;
        lua::Table::readField(L, -1, "maxAngle", lean.maxAngle);
        lua::Table::readField(L, -1, "springConstant", lean.springConstant);
        lua::Table::readField(L, -1, "springDamping", lean.springDamping);
        options.lean = lean;
    }

    lua_pop(L, 1);
}

WheeledVehicle3DBinding::Vehicle::Options WheeledVehicle3DBinding::readOptions(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kVehicleFields});
    Vehicle::Options options;
    if (lua_getfield(L, index, "shape") == LUA_TNIL) {
        luaL_error(L, "A 3D vehicle needs the option \"shape\", the shape of its chassis, such as \"physics3d.newBox({1.8, 0.8, 4.2})\".");
    }

    options.shape = CollisionShape3DBinding::check(L, -1);
    lua_pop(L, 1);
    lua::Table::readField(L, index, "position", options.position);
    lua::Table::readField(L, index, "rotation", options.rotation);
    lua::Table::readField(L, index, "mass", options.mass);
    if (lua_getfield(L, index, "centerOfMass") != LUA_TNIL) {
        options.centerOfMass = lua::Stack::read<haylen::math::Vec3>(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "category") != LUA_TNIL) {
        options.category = BodyBinding::readCategories(L, -1, "a 3D vehicle", "category");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "mask") != LUA_TNIL) {
        options.mask = BodyBinding::readCategories(L, -1, "a 3D vehicle", "mask");
    }

    lua_pop(L, 1);
    lua::Table::readField(L, index, "up", options.up);
    lua::Table::readField(L, index, "forward", options.forward);
    lua::Table::readField(L, index, "maxPitchRollAngle", options.maxPitchRollAngle);
    lua::Table::readField(L, index, "differentialLimitedSlipRatio", options.differentialLimitedSlipRatio);
    readWheels(L, index, options);
    VehicleParts3DBinding::readEngine(L, index, options.engine);
    VehicleParts3DBinding::readGearbox(L, index, options.gearbox);
    readDifferentials(L, index, options);
    readAntiRollBars(L, index, options);
    readLean(L, index, options);
    return options;
}

// Makes a vehicle with `world:addWheeledVehicle(options)`. Its user value is the world object.
int WheeledVehicle3DBinding::addWheeledVehicle(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::World>& world = lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    Vehicle::Options options = readOptions(L, 2);
    lua::Userdata::emplace<ScriptedVehicle>(L, world, std::move(options));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    return 1;
}

// Returns the state of the wheel at the place `wheel(index)`, counted from 1.
int WheeledVehicle3DBinding::wheel(lua_State* L) {
    Vehicle& vehicle = check(L);
    const lua_Integer place = luaL_checkinteger(L, 2);
    luaL_argcheck(L, place >= 1 && static_cast<std::size_t>(place) <= vehicle.getWheelCount(), 2, "the wheel index is outside the vehicle");
    const haylen::physics3d::VehicleWheelState3D state = vehicle.getWheel(static_cast<std::size_t>(place - 1));
    lua_getiuservalue(L, 1, 1);
    VehicleParts3DBinding::pushWheel(L, -1, state);
    lua_remove(L, -2);
    return 1;
}

int WheeledVehicle3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedVehicle>(L, 1).helper.destroy();
    return 0;
}

int WheeledVehicle3DBinding::isValid(lua_State* L) {
    const ScriptedVehicle& scripted = lua::Userdata::check<ScriptedVehicle>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

template <float WheeledVehicle3DBinding::Vehicle::Input::* Field> int WheeledVehicle3DBinding::getInput(lua_State* L) {
    lua::Stack::push(L, check(L).getInput().*Field);
    return 1;
}

template <float WheeledVehicle3DBinding::Vehicle::Input::* Field> int WheeledVehicle3DBinding::setInput(lua_State* L) {
    Vehicle& vehicle = check(L);
    Vehicle::Input input = vehicle.getInput();
    input.*Field = lua::Stack::read<float>(L, 3);
    vehicle.setInput(input);
    return 0;
}

int WheeledVehicle3DBinding::getRPM(lua_State* L) {
    lua::Stack::push(L, check(L).getEngineRPM());
    return 1;
}

int WheeledVehicle3DBinding::getGear(lua_State* L) {
    lua_pushinteger(L, check(L).getGear());
    return 1;
}

int WheeledVehicle3DBinding::setGear(lua_State* L) {
    check(L).setGear(static_cast<int>(luaL_checkinteger(L, 3)));
    return 0;
}

int WheeledVehicle3DBinding::getWheelCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getWheelCount()));
    return 1;
}

int WheeledVehicle3DBinding::getBody(lua_State* L) {
    const haylen::physics3d::Body body = check(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, body);
    lua_remove(L, -2);
    return 1;
}

void WheeledVehicle3DBinding::install(lua_State* L) {
    using Input = Vehicle::Input;
    lua::ClassBuilder<ScriptedVehicle>(L).function("wheel", &lua::Binding::native<&wheel>).function("destroy", &lua::Binding::native<&destroy>).property("valid", &isValid).property("forward", &lua::Binding::native<&getInput<&Input::forward>>, &lua::Binding::native<&setInput<&Input::forward>>).property("right", &lua::Binding::native<&getInput<&Input::right>>, &lua::Binding::native<&setInput<&Input::right>>).property("brake", &lua::Binding::native<&getInput<&Input::brake>>, &lua::Binding::native<&setInput<&Input::brake>>).property("handBrake", &lua::Binding::native<&getInput<&Input::handBrake>>, &lua::Binding::native<&setInput<&Input::handBrake>>).property("rpm", &lua::Binding::native<&getRPM>).property("gear", &lua::Binding::native<&getGear>, &lua::Binding::native<&setGear>).property("wheelCount", &lua::Binding::native<&getWheelCount>).property("body", &lua::Binding::native<&getBody>).install();
}

} // namespace haylen::lua::physics3d
