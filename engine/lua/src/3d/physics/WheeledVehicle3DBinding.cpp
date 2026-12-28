#include "3d/physics/WheeledVehicle3DBinding.hpp"

#include <memory>

#include "3d/physics/Vehicle3DBinding.hpp"
#include "3d/physics/VehicleParts3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "physics/HelperObjects.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

void WheeledVehicle3DBinding::readWheels(lua_State* L, int index, Vehicle::Options& options) {
    const lua_Integer count = VehicleParts3DBinding::pushWheels(L, index);
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "wheels", item, LUA_TTABLE);
        const lua::Options fields(L, -1, {VehicleParts3DBinding::kWheelFields, kWheelFields});
        Vehicle::Wheel wheel;
        VehicleParts3DBinding::readWheel(fields, wheel);
        fields.read("steeringAxis", wheel.steeringAxis);
        fields.read("maxSteerAngle", wheel.maxSteerAngle);
        fields.read("maxBrakeTorque", wheel.maxBrakeTorque);
        fields.read("maxHandBrakeTorque", wheel.maxHandBrakeTorque);
        fields.read("longitudinalFriction", wheel.longitudinalFriction);
        fields.read("lateralFriction", wheel.lateralFriction);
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
            const lua::Options fields(L, -1, {kDifferentialFields});
            Vehicle::Differential differential;
            VehicleParts3DBinding::readWheelIndex(L, -1, "leftWheel", differential.leftWheel);
            VehicleParts3DBinding::readWheelIndex(L, -1, "rightWheel", differential.rightWheel);
            fields.read("ratio", differential.ratio);
            fields.read("leftRightSplit", differential.leftRightSplit);
            fields.read("limitedSlipRatio", differential.limitedSlipRatio);
            fields.read("engineTorqueRatio", differential.engineTorqueRatio);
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
            const lua::Options fields(L, -1, {kAntiRollBarFields});
            Vehicle::AntiRollBar bar;
            VehicleParts3DBinding::readWheelIndex(L, -1, "leftWheel", bar.leftWheel);
            VehicleParts3DBinding::readWheelIndex(L, -1, "rightWheel", bar.rightWheel);
            fields.read("stiffness", bar.stiffness);
            options.antiRollBars.push_back(bar);
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
}

void WheeledVehicle3DBinding::readLean(lua_State* L, int index, Vehicle::Options& options) {
    if (lua_getfield(L, index, "lean") != LUA_TNIL) {
        lua::Table::requireType(L, "lean", LUA_TTABLE);
        const lua::Options fields(L, -1, {kLeanFields});
        Vehicle::Lean lean;
        fields.read("maxAngle", lean.maxAngle);
        fields.read("springConstant", lean.springConstant);
        fields.read("springDamping", lean.springDamping);
        options.lean = lean;
    }

    lua_pop(L, 1);
}

WheeledVehicle3DBinding::Vehicle::Options WheeledVehicle3DBinding::readOptions(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {VehicleParts3DBinding::kChassisFields, kVehicleFields});
    Vehicle::Options options;
    VehicleParts3DBinding::readChassis(L, index, fields, options);
    fields.read("differentialLimitedSlipRatio", options.differentialLimitedSlipRatio);
    fields.read("steeringSpeed", options.steeringSpeed);
    fields.read("highSpeedLock", options.highSpeedLock);
    fields.read("highSpeed", options.highSpeed);
    fields.read("tractionControl", options.tractionControl);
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
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    Vehicle::Options options = readOptions(L, 2);
    lua::Userdata::emplace<ScriptedVehicle>(L, world, std::make_shared<Vehicle>(*world, std::move(options)));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1);
    return 1;
}

void WheeledVehicle3DBinding::install(lua_State* L) {
    using Input = Vehicle::Input;
    using Parts = VehicleParts3DBinding;
    lua::ClassBuilder<ScriptedVehicle>(L).function("wheel", &lua::Binding::native<&Parts::wheel<Vehicle>>).function("destroy", &lua::Binding::native<&Parts::destroy<Vehicle>>).property("valid", &Parts::isValid<Vehicle>).property("forward", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::forward>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::forward>>).property("right", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::right>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::right>>).property("brake", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::brake>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::brake>>).property("handBrake", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::handBrake>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::handBrake>>).property("steering", &lua::Binding::native<&getSteering>).property("rpm", &lua::Binding::native<&Parts::getRPM<Vehicle>>).property("gear", &lua::Binding::native<&Parts::getGear<Vehicle>>, &lua::Binding::native<&Parts::setGear<Vehicle>>).property("wheelCount", &lua::Binding::native<&Parts::getWheelCount<Vehicle>>).property("body", &lua::Binding::native<&Parts::getBody<Vehicle>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<ScriptedVehicle>>).install();
    lua::physics::HelperObjects<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::WheeledVehicle3D, Vehicle3DBinding>::add(L);
}

} // namespace haylen::lua::physics3d
