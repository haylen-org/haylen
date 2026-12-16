#include "3d/physics/WheeledVehicle3DBinding.hpp"

#include <memory>

#include "3d/physics/VehicleParts3DBinding.hpp"
#include "3d/physics/WorldBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

void WheeledVehicle3DBinding::readWheels(lua_State* L, int index, Vehicle::Options& options) {
    const lua_Integer count = VehicleParts3DBinding::pushWheels(L, index);
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "wheels", item, LUA_TTABLE);
        lua::Table::checkFields(L, -1, {VehicleParts3DBinding::kWheelFields, kWheelFields});
        Vehicle::Wheel wheel;
        VehicleParts3DBinding::readWheel(L, -1, wheel);
        lua::Table::readField(L, -1, "steeringAxis", wheel.steeringAxis);
        lua::Table::readField(L, -1, "maxSteerAngle", wheel.maxSteerAngle);
        lua::Table::readField(L, -1, "maxBrakeTorque", wheel.maxBrakeTorque);
        lua::Table::readField(L, -1, "maxHandBrakeTorque", wheel.maxHandBrakeTorque);
        lua::Table::readField(L, -1, "longitudinalFriction", wheel.longitudinalFriction);
        lua::Table::readField(L, -1, "lateralFriction", wheel.lateralFriction);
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
    lua::Table::checkFields(L, index, {VehicleParts3DBinding::kChassisFields, kVehicleFields});
    Vehicle::Options options;
    VehicleParts3DBinding::readChassis(L, index, options);
    lua::Table::readField(L, index, "differentialLimitedSlipRatio", options.differentialLimitedSlipRatio);
    lua::Table::readField(L, index, "steeringSpeed", options.steeringSpeed);
    lua::Table::readField(L, index, "highSpeedLock", options.highSpeedLock);
    lua::Table::readField(L, index, "highSpeed", options.highSpeed);
    readWheels(L, index, options);
    VehicleParts3DBinding::readEngine(L, index, options.engine);
    VehicleParts3DBinding::readGearbox(L, index, options.gearbox);
    readDifferentials(L, index, options);
    readAntiRollBars(L, index, options);
    readLean(L, index, options);
    return options;
}

int WheeledVehicle3DBinding::getSteering(lua_State* L) {
    lua::Stack::push(L, VehicleParts3DBinding::check<Vehicle>(L).getSteering());
    return 1;
}

// Makes a vehicle with `world:addWheeledVehicle(options)`. Its user value is the world object.
int WheeledVehicle3DBinding::addWheeledVehicle(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::World>& world = lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    Vehicle::Options options = readOptions(L, 2);
    lua::Userdata::emplace<ScriptedVehicle>(L, world, std::move(options));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    WorldBinding::keepHelper(L, 1, -1);
    return 1;
}

void WheeledVehicle3DBinding::install(lua_State* L) {
    using Input = Vehicle::Input;
    using Parts = VehicleParts3DBinding;
    lua::ClassBuilder<ScriptedVehicle>(L).function("wheel", &lua::Binding::native<&Parts::wheel<Vehicle>>).function("destroy", &lua::Binding::native<&Parts::destroy<Vehicle>>).property("valid", &Parts::isValid<Vehicle>).property("forward", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::forward>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::forward>>).property("right", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::right>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::right>>).property("brake", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::brake>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::brake>>).property("handBrake", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::handBrake>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::handBrake>>).property("steering", &lua::Binding::native<&getSteering>).property("rpm", &lua::Binding::native<&Parts::getRPM<Vehicle>>).property("gear", &lua::Binding::native<&Parts::getGear<Vehicle>>, &lua::Binding::native<&Parts::setGear<Vehicle>>).property("wheelCount", &lua::Binding::native<&Parts::getWheelCount<Vehicle>>).property("body", &lua::Binding::native<&Parts::getBody<Vehicle>>).install();
}

} // namespace haylen::lua::physics3d
