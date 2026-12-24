#include "2d/physics/Vehicle2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "2d/physics/BodyComponent2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Owner2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/TopDownVehicle2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "physics/HelperObjects.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Vehicle2D>> {
    static constexpr const char* kName = "haylen.Vehicle2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Vehicle2D>;
};

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TopDownVehicle2D>> {
    static constexpr const char* kName = "haylen.TopDownVehicle2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TopDownVehicle2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::Vehicle2D& Vehicle2DBinding::checkVehicle(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::Vehicle2D>::check(L, "vehicle");
}

haylen::physics2d::TopDownVehicle2D& Vehicle2DBinding::checkTopDown(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::TopDownVehicle2D>::check(L, "vehicle");
}

// Builds a car with `world:addVehicle({position, chassisWidth, chassisHeight, wheelRadius, rearWheel, frontWheel, acceleration, topSpeed, brakeAcceleration, centerOfMass, airControl, antiRoll, drive, ...})`. Its user value is the world object.
int Vehicle2DBinding::addVehicle(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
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

    const auto vehicle = std::make_shared<haylen::physics2d::Vehicle2D>(*world, options);
    lua::Userdata::emplace<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Vehicle2D>>(L, world, vehicle);
    Owner2DBinding<haylen::physics2d::Vehicle2D>::keep(L, vehicle->getBody().getId());
    return 1;
}

int Vehicle2DBinding::vehicleBody(lua_State* L) {
    const haylen::physics2d::Body2D body = checkVehicle(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int Vehicle2DBinding::vehicleRearWheel(lua_State* L) {
    const haylen::physics2d::Body2D body = checkVehicle(L).getRearWheel();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int Vehicle2DBinding::vehicleFrontWheel(lua_State* L) {
    const haylen::physics2d::Body2D body = checkVehicle(L).getFrontWheel();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int Vehicle2DBinding::vehicleJoints(lua_State* L) {
    const haylen::physics2d::Vehicle2D& vehicle = checkVehicle(L);
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::pushList(L, -1, std::vector<haylen::physics2d::Joint2D>(vehicle.getJoints().begin(), vehicle.getJoints().end()));
    return 1;
}

int Vehicle2DBinding::vehicleGetForward(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).getForward());
    return 1;
}

int Vehicle2DBinding::vehicleSetForward(lua_State* L) {
    checkVehicle(L).setForward(lua::Stack::read<float>(L, 3));
    return 0;
}

int Vehicle2DBinding::vehicleGetBrake(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).getBrake());
    return 1;
}

int Vehicle2DBinding::vehicleSetBrake(lua_State* L) {
    checkVehicle(L).setBrake(lua::Stack::read<float>(L, 3));
    return 0;
}

int Vehicle2DBinding::vehicleOnGround(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).isOnGround());
    return 1;
}

int Vehicle2DBinding::vehicleSpeed(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).getSpeed());
    return 1;
}

int Vehicle2DBinding::vehicleDrive(lua_State* L) {
    lua::Stack::push(L, checkVehicle(L).getOptions().drive);
    return 1;
}

// Builds a car seen from above with `world:addTopDownVehicle({position, rotation, length, width, acceleration, topSpeed, grip, maxSteerAngle, drive, ...})`. Its user value is the world object.
int Vehicle2DBinding::addTopDownVehicle(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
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

    const auto vehicle = std::make_shared<haylen::physics2d::TopDownVehicle2D>(*world, options);
    lua::Userdata::emplace<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TopDownVehicle2D>>(L, world, vehicle);
    Owner2DBinding<haylen::physics2d::TopDownVehicle2D>::keep(L, vehicle->getBody().getId());
    return 1;
}

int Vehicle2DBinding::topDownBody(lua_State* L) {
    const haylen::physics2d::Body2D body = checkTopDown(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int Vehicle2DBinding::topDownGetForward(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getForward());
    return 1;
}

int Vehicle2DBinding::topDownSetForward(lua_State* L) {
    checkTopDown(L).setForward(lua::Stack::read<float>(L, 3));
    return 0;
}

int Vehicle2DBinding::topDownGetRight(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getRight());
    return 1;
}

int Vehicle2DBinding::topDownSetRight(lua_State* L) {
    checkTopDown(L).setRight(lua::Stack::read<float>(L, 3));
    return 0;
}

int Vehicle2DBinding::topDownGetBrake(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getBrake());
    return 1;
}

int Vehicle2DBinding::topDownSetBrake(lua_State* L) {
    checkTopDown(L).setBrake(lua::Stack::read<float>(L, 3));
    return 0;
}

int Vehicle2DBinding::topDownGetHandBrake(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).isHandBrake());
    return 1;
}

int Vehicle2DBinding::topDownSetHandBrake(lua_State* L) {
    checkTopDown(L).setHandBrake(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Vehicle2DBinding::topDownSteeringAngle(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getSteeringAngle());
    return 1;
}

int Vehicle2DBinding::topDownSpeed(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getSpeed());
    return 1;
}

int Vehicle2DBinding::topDownSlip(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).getSlip());
    return 1;
}

int Vehicle2DBinding::topDownDrifting(lua_State* L) {
    lua::Stack::push(L, checkTopDown(L).isDrifting());
    return 1;
}

void Vehicle2DBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Vehicle2D>>(L).function("joints", &lua::Binding::native<&vehicleJoints>).function("destroy", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Vehicle2D>::destroy>).property("body", &lua::Binding::native<&vehicleBody>).property("rearWheel", &lua::Binding::native<&vehicleRearWheel>).property("frontWheel", &lua::Binding::native<&vehicleFrontWheel>).property("forward", &lua::Binding::native<&vehicleGetForward>, &lua::Binding::native<&vehicleSetForward>).property("brake", &lua::Binding::native<&vehicleGetBrake>, &lua::Binding::native<&vehicleSetBrake>).property("onGround", &lua::Binding::native<&vehicleOnGround>).property("speed", &lua::Binding::native<&vehicleSpeed>).property("drive", &lua::Binding::native<&vehicleDrive>).property("valid", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Vehicle2D>::isValid>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Vehicle2D>>>).install();
    lua::physics::HelperObjects<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Vehicle2D, BodyComponent2DBinding>::add(L);
    lua::ClassBuilder<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TopDownVehicle2D>>(L).function("destroy", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::TopDownVehicle2D>::destroy>).property("body", &lua::Binding::native<&topDownBody>).property("forward", &lua::Binding::native<&topDownGetForward>, &lua::Binding::native<&topDownSetForward>).property("right", &lua::Binding::native<&topDownGetRight>, &lua::Binding::native<&topDownSetRight>).property("brake", &lua::Binding::native<&topDownGetBrake>, &lua::Binding::native<&topDownSetBrake>).property("handBrake", &lua::Binding::native<&topDownGetHandBrake>, &lua::Binding::native<&topDownSetHandBrake>).property("steeringAngle", &lua::Binding::native<&topDownSteeringAngle>).property("speed", &lua::Binding::native<&topDownSpeed>).property("slip", &lua::Binding::native<&topDownSlip>).property("drifting", &lua::Binding::native<&topDownDrifting>).property("valid", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::TopDownVehicle2D>::isValid>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TopDownVehicle2D>>>).install();
    lua::physics::HelperObjects<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TopDownVehicle2D, BodyComponent2DBinding>::add(L);
}

} // namespace haylen::lua::physics2d
