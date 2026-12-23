#include "2d/physics/VehicleBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/ScriptedOwner.hpp"
#include "haylen/2d/physics/TopDownVehicle2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics2d::ScriptedOwner<haylen::physics2d::Vehicle2D>> {
    static constexpr const char* kName = "haylen.Vehicle2D";
    using Storage = lua::physics2d::ScriptedOwner<haylen::physics2d::Vehicle2D>;
};

template <> struct Type<lua::physics2d::ScriptedOwner<haylen::physics2d::TopDownVehicle2D>> {
    static constexpr const char* kName = "haylen.TopDownVehicle2D";
    using Storage = lua::physics2d::ScriptedOwner<haylen::physics2d::TopDownVehicle2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::Vehicle2D& VehicleBinding::checkVehicle(lua_State* L) {
    haylen::physics2d::Vehicle2D& vehicle = lua::Userdata::check<ScriptedOwner<haylen::physics2d::Vehicle2D>>(L, 1).object;
    if (!vehicle.isValid()) {
        throw std::runtime_error("The vehicle was destroyed.");
    }

    return vehicle;
}

haylen::physics2d::TopDownVehicle2D& VehicleBinding::checkTopDown(lua_State* L) {
    haylen::physics2d::TopDownVehicle2D& vehicle = lua::Userdata::check<ScriptedOwner<haylen::physics2d::TopDownVehicle2D>>(L, 1).object;
    if (!vehicle.isValid()) {
        throw std::runtime_error("The vehicle was destroyed.");
    }

    return vehicle;
}

// Builds a car with `world:addVehicle({position, chassisWidth, chassisHeight, wheelRadius, rearWheel, frontWheel, acceleration, topSpeed, brakeAcceleration, centerOfMass, airControl, antiRoll, drive, ...})`. Its user value is the world object.
int VehicleBinding::addVehicle(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::World2D>& world = lua::Userdata::checkShared<haylen::physics2d::World2D>(L, 1);
    haylen::physics2d::Vehicle2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kVehicleFields});
        fields.read("position", options.position);
        fields.read("chassisWidth", options.chassisSize.x);
        fields.read("chassisHeight", options.chassisSize.y);
        fields.read("wheelRadius", options.wheelRadius);
        fields.read("rearWheel", options.rearWheel);
        fields.read("frontWheel", options.frontWheel);
        fields.read("density", options.density);
        fields.read("wheelDensity", options.wheelDensity);
        fields.read("wheelFriction", options.wheelFriction);
        fields.read("suspensionFrequency", options.suspensionFrequency);
        fields.read("suspensionDamping", options.suspensionDamping);
        fields.read("suspensionTravel", options.suspensionTravel);
        fields.read("acceleration", options.acceleration);
        fields.read("topSpeed", options.topSpeed);
        fields.read("brakeAcceleration", options.brakeAcceleration);
        fields.read("centerOfMass", options.centerOfMass);
        fields.read("airControl", options.airControl);
        fields.read("antiRoll", options.antiRoll);
        fields.read("drive", options.drive);
        fields.read("bullet", options.bullet);
        options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, options.filter);
    }

    lua::Userdata::emplace<ScriptedOwner<haylen::physics2d::Vehicle2D>>(L, world, options);
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    return 1;
}

int VehicleBinding::vehicleBody(lua_State* L) {
    const haylen::physics2d::Body2D body = checkVehicle(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int VehicleBinding::vehicleRearWheel(lua_State* L) {
    const haylen::physics2d::Body2D body = checkVehicle(L).getRearWheel();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int VehicleBinding::vehicleFrontWheel(lua_State* L) {
    const haylen::physics2d::Body2D body = checkVehicle(L).getFrontWheel();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int VehicleBinding::vehicleJoints(lua_State* L) {
    const haylen::physics2d::Vehicle2D& vehicle = checkVehicle(L);
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::pushList(L, -1, std::vector<haylen::physics2d::Joint2D>(vehicle.getJoints().begin(), vehicle.getJoints().end()));
    return 1;
}

int VehicleBinding::vehicleGetForward(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).getForward());
    return 1;
}

int VehicleBinding::vehicleSetForward(lua_State* L) {
    checkVehicle(L).setForward(lua::Stack::read<float>(L, 3));
    return 0;
}

int VehicleBinding::vehicleGetBrake(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).getBrake());
    return 1;
}

int VehicleBinding::vehicleSetBrake(lua_State* L) {
    checkVehicle(L).setBrake(lua::Stack::read<float>(L, 3));
    return 0;
}

int VehicleBinding::vehicleOnGround(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).isOnGround());
    return 1;
}

int VehicleBinding::vehicleSpeed(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).getSpeed());
    return 1;
}

int VehicleBinding::vehicleDrive(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedOwner<haylen::physics2d::Vehicle2D>>(L, 1).object.getOptions().drive);
    return 1;
}

int VehicleBinding::vehicleDestroy(lua_State* L) {
    lua::Userdata::check<ScriptedOwner<haylen::physics2d::Vehicle2D>>(L, 1).object.destroy();
    return 0;
}

int VehicleBinding::vehicleValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedOwner<haylen::physics2d::Vehicle2D>>(L, 1).object.isValid());
    return 1;
}

// Builds a car seen from above with `world:addTopDownVehicle({position, rotation, length, width, acceleration, topSpeed, grip, maxSteerAngle, drive, ...})`. Its user value is the world object.
int VehicleBinding::addTopDownVehicle(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::World2D>& world = lua::Userdata::checkShared<haylen::physics2d::World2D>(L, 1);
    haylen::physics2d::TopDownVehicle2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kTopDownFields});
        fields.read("position", options.position);
        fields.read("rotation", options.rotation);
        fields.read("length", options.size.x);
        fields.read("width", options.size.y);
        fields.read("density", options.density);
        fields.read("friction", options.friction);
        fields.read("restitution", options.restitution);
        fields.read("frontAxle", options.frontAxle);
        fields.read("rearAxle", options.rearAxle);
        fields.read("acceleration", options.acceleration);
        fields.read("reverseAcceleration", options.reverseAcceleration);
        fields.read("topSpeed", options.topSpeed);
        fields.read("reverseSpeed", options.reverseSpeed);
        fields.read("brakeAcceleration", options.brakeAcceleration);
        fields.read("grip", options.grip);
        fields.read("handBrakeGrip", options.handBrakeGrip);
        fields.read("maxSteerAngle", options.maxSteerAngle);
        fields.read("steeringSpeed", options.steeringSpeed);
        fields.read("highSpeedLock", options.highSpeedLock);
        fields.read("rollingDrag", options.rollingDrag);
        fields.read("angularDamping", options.angularDamping);
        fields.read("drive", options.drive);
        fields.read("bullet", options.bullet);
        options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, options.filter);
    }

    lua::Userdata::emplace<ScriptedOwner<haylen::physics2d::TopDownVehicle2D>>(L, world, options);
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    return 1;
}

int VehicleBinding::topDownBody(lua_State* L) {
    const haylen::physics2d::Body2D body = checkTopDown(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int VehicleBinding::topDownGetForward(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getForward());
    return 1;
}

int VehicleBinding::topDownSetForward(lua_State* L) {
    checkTopDown(L).setForward(lua::Stack::read<float>(L, 3));
    return 0;
}

int VehicleBinding::topDownGetRight(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getRight());
    return 1;
}

int VehicleBinding::topDownSetRight(lua_State* L) {
    checkTopDown(L).setRight(lua::Stack::read<float>(L, 3));
    return 0;
}

int VehicleBinding::topDownGetBrake(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getBrake());
    return 1;
}

int VehicleBinding::topDownSetBrake(lua_State* L) {
    checkTopDown(L).setBrake(lua::Stack::read<float>(L, 3));
    return 0;
}

int VehicleBinding::topDownGetHandBrake(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).isHandBrake());
    return 1;
}

int VehicleBinding::topDownSetHandBrake(lua_State* L) {
    checkTopDown(L).setHandBrake(lua::Stack::read<bool>(L, 3));
    return 0;
}

int VehicleBinding::topDownSteeringAngle(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getSteeringAngle());
    return 1;
}

int VehicleBinding::topDownSpeed(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getSpeed());
    return 1;
}

int VehicleBinding::topDownSlip(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getSlip());
    return 1;
}

int VehicleBinding::topDownDrifting(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).isDrifting());
    return 1;
}

int VehicleBinding::topDownDestroy(lua_State* L) {
    lua::Userdata::check<ScriptedOwner<haylen::physics2d::TopDownVehicle2D>>(L, 1).object.destroy();
    return 0;
}

int VehicleBinding::topDownValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedOwner<haylen::physics2d::TopDownVehicle2D>>(L, 1).object.isValid());
    return 1;
}

void VehicleBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedOwner<haylen::physics2d::Vehicle2D>>(L).function("joints", &lua::Binding::native<&vehicleJoints>).function("destroy", &lua::Binding::native<&vehicleDestroy>).property("body", &lua::Binding::native<&vehicleBody>).property("rearWheel", &lua::Binding::native<&vehicleRearWheel>).property("frontWheel", &lua::Binding::native<&vehicleFrontWheel>).property("forward", &lua::Binding::native<&vehicleGetForward>, &lua::Binding::native<&vehicleSetForward>).property("brake", &lua::Binding::native<&vehicleGetBrake>, &lua::Binding::native<&vehicleSetBrake>).property("onGround", &lua::Binding::native<&vehicleOnGround>).property("speed", &lua::Binding::native<&vehicleSpeed>).property("drive", &lua::Binding::native<&vehicleDrive>).property("valid", &lua::Binding::native<&vehicleValid>).install();
    lua::ClassBuilder<ScriptedOwner<haylen::physics2d::TopDownVehicle2D>>(L).function("destroy", &lua::Binding::native<&topDownDestroy>).property("body", &lua::Binding::native<&topDownBody>).property("forward", &lua::Binding::native<&topDownGetForward>, &lua::Binding::native<&topDownSetForward>).property("right", &lua::Binding::native<&topDownGetRight>, &lua::Binding::native<&topDownSetRight>).property("brake", &lua::Binding::native<&topDownGetBrake>, &lua::Binding::native<&topDownSetBrake>).property("handBrake", &lua::Binding::native<&topDownGetHandBrake>, &lua::Binding::native<&topDownSetHandBrake>).property("steeringAngle", &lua::Binding::native<&topDownSteeringAngle>).property("speed", &lua::Binding::native<&topDownSpeed>).property("slip", &lua::Binding::native<&topDownSlip>).property("drifting", &lua::Binding::native<&topDownDrifting>).property("valid", &lua::Binding::native<&topDownValid>).install();
}

} // namespace haylen::lua::physics2d
