#include "3d/physics/TrackedVehicle3DBinding.hpp"

#include <memory>
#include <stdexcept>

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

void TrackedVehicle3DBinding::readWheels(lua_State* L, int index, Vehicle::Options& options) {
    const lua_Integer count = VehicleParts3DBinding::pushWheels(L, index);
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "wheels", item, LUA_TTABLE);
        const lua::Options fields(L, -1, {VehicleParts3DBinding::kWheelFields, kWheelFields});
        Vehicle::Wheel wheel;
        VehicleParts3DBinding::readWheel(fields, wheel);
        fields.read("longitudinalFriction", wheel.longitudinalFriction);
        fields.read("lateralFriction", wheel.lateralFriction);
        options.wheels.push_back(wheel);
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

// A track names its wheels and its driven wheel by their places in the list of wheels, counted from 1.
void TrackedVehicle3DBinding::readTrack(lua_State* L, int index, const char* field, Vehicle::Track& track) {
    const bool present = lua_getfield(L, index, field) == LUA_TTABLE;
    const bool named = present && lua_getfield(L, -1, "wheels") == LUA_TTABLE && lua_getfield(L, -2, "drivenWheel") == LUA_TNUMBER;
    if (!named) {
        throw std::runtime_error("A 3D tracked vehicle needs the options \"leftTrack\" and \"rightTrack\", tables of \"wheels\", the places of the wheels of the track in the list of wheels, and \"drivenWheel\", the place of the wheel that the engine turns, such as {wheels = {1, 2, 3}, drivenWheel = 3}.");
    }

    lua_pop(L, 2);
    const lua::Options fields(L, -1, {kTrackFields});
    lua_getfield(L, -1, "wheels");
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "wheels", item, LUA_TNUMBER);
        const lua_Integer place = lua_tointeger(L, -1);
        track.wheels.push_back(place >= 1 ? static_cast<std::size_t>(place - 1) : static_cast<std::size_t>(-1));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    VehicleParts3DBinding::readWheelIndex(L, -1, "drivenWheel", track.drivenWheel);
    fields.read("inertia", track.inertia);
    fields.read("angularDamping", track.angularDamping);
    fields.read("maxBrakeTorque", track.maxBrakeTorque);
    fields.read("differentialRatio", track.differentialRatio);
    lua_pop(L, 1);
}

TrackedVehicle3DBinding::Vehicle::Options TrackedVehicle3DBinding::readOptions(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {VehicleParts3DBinding::kChassisFields, kVehicleFields});
    Vehicle::Options options;
    VehicleParts3DBinding::readChassis(L, index, fields, options);
    readWheels(L, index, options);
    readTrack(L, index, "leftTrack", options.leftTrack);
    readTrack(L, index, "rightTrack", options.rightTrack);
    VehicleParts3DBinding::readEngine(L, index, options.engine);
    VehicleParts3DBinding::readGearbox(L, index, options.gearbox);
    return options;
}

// Makes a vehicle with `world:addTrackedVehicle(options)`. Its user value is the world object.
int TrackedVehicle3DBinding::addTrackedVehicle(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    Vehicle::Options options = readOptions(L, 2);
    lua::Userdata::emplace<ScriptedVehicle>(L, world, std::make_shared<Vehicle>(*world, std::move(options)));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1);
    return 1;
}

void TrackedVehicle3DBinding::install(lua_State* L) {
    using Input = Vehicle::Input;
    using Parts = VehicleParts3DBinding;
    lua::ClassBuilder<ScriptedVehicle>(L).function("wheel", &lua::Binding::native<&Parts::wheel<Vehicle>>).function("destroy", &lua::Binding::native<&Parts::destroy<Vehicle>>).property("valid", &Parts::isValid<Vehicle>).property("forward", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::forward>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::forward>>).property("leftRatio", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::leftRatio>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::leftRatio>>).property("rightRatio", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::rightRatio>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::rightRatio>>).property("brake", &lua::Binding::native<&Parts::getInput<Vehicle, &Input::brake>>, &lua::Binding::native<&Parts::setInput<Vehicle, &Input::brake>>).property("rpm", &lua::Binding::native<&Parts::getRPM<Vehicle>>).property("gear", &lua::Binding::native<&Parts::getGear<Vehicle>>, &lua::Binding::native<&Parts::setGear<Vehicle>>).property("wheelCount", &lua::Binding::native<&Parts::getWheelCount<Vehicle>>).property("body", &lua::Binding::native<&Parts::getBody<Vehicle>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<ScriptedVehicle>>).install();
    lua::physics::HelperObjects<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::TrackedVehicle3D, Vehicle3DBinding>::add(L);
}

} // namespace haylen::lua::physics3d
