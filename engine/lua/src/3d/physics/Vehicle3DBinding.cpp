#include "3d/physics/Vehicle3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>

#include "3d/nodes/Nodes3DBinding.hpp"
#include "3d/physics/Joint3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/ScriptedBody3D.hpp"
#include "3d/physics/VehicleParts3DBinding.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::Vehicle3D;

void Vehicle3DBinding::install(lua_State* L) {
    using Input = Vehicle3D::Input;
    lua_newtable(L);
    lua_createtable(L, 0, 1);
    lua_pushliteral(L, "v");
    lua_setfield(L, -2, "__mode");
    lua_setmetatable(L, -2);
    lua_setfield(L, LUA_REGISTRYINDEX, kWorlds);
    lua::ClassBuilder<Vehicle3D>(L).property("valid", &lua::Binding::native<&valid>).property("built", &lua::Binding::native<&built>).property("forward", &lua::Binding::native<&getInput<&Input::forward>>, &lua::Binding::native<&setInput<&Input::forward>>).property("right", &lua::Binding::native<&getInput<&Input::right>>, &lua::Binding::native<&setInput<&Input::right>>).property("brake", &lua::Binding::native<&getInput<&Input::brake>>, &lua::Binding::native<&setInput<&Input::brake>>).property("handBrake", &lua::Binding::native<&getInput<&Input::handBrake>>, &lua::Binding::native<&setInput<&Input::handBrake>>).property("leftRatio", &lua::Binding::native<&getInput<&Input::leftRatio>>, &lua::Binding::native<&setInput<&Input::leftRatio>>).property("rightRatio", &lua::Binding::native<&getInput<&Input::rightRatio>>, &lua::Binding::native<&setInput<&Input::rightRatio>>).property("rpm", &lua::Binding::native<&rpm>).property("gear", &lua::Binding::native<&getGear>, &lua::Binding::native<&setGear>).property("wheelCount", &lua::Binding::native<&wheelCount>).property("body", &lua::Binding::native<&body>).function("wheel", &lua::Binding::native<&wheel>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Vehicle3D>>).install();
}

void Vehicle3DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&create>);
    lua_setfield(L, -2, "vehicle");
    lua_pushcfunction(L, &lua::Binding::native<&componentBody>);
    lua_setfield(L, -2, "body");
    lua_pushcfunction(L, &lua::Binding::native<&bodyNode>);
    lua_setfield(L, -2, "node");
}

void Vehicle3DBinding::addWorld(lua_State* L, int index) {
    const int object = lua_absindex(L, index);
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, object);
    lua_getfield(L, LUA_REGISTRYINDEX, kWorlds);
    lua_pushvalue(L, object);
    lua_rawsetp(L, -2, world.get());
    lua_pop(L, 1);
}

// Returns the handle of a vehicle component with `vehicle(component)`.
int Vehicle3DBinding::create(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Userdata::emplace<Vehicle3D>(L, Vehicle3D(component));
    return 1;
}

Vehicle3D& Vehicle3DBinding::check(lua_State* L) {
    return lua::Userdata::check<Vehicle3D>(L, 1);
}

void Vehicle3DBinding::pushWorld(lua_State* L, const Vehicle3D& vehicle) {
    pushTreeWorld(L, vehicle.getComponent().getNode());
    if (lua_isnil(L, -1)) {
        throw std::logic_error("The vehicle has no physics world. Give the world of its tree one with \"physics3d.world\" first.");
    }
}

void Vehicle3DBinding::pushTreeWorld(lua_State* L, const haylen::nodes::Node& node) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D> world = lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().findTreeWorld(haylen::nodes3d::Node3D::from(node).getTree());
    lua_getfield(L, LUA_REGISTRYINDEX, kWorlds);
    if (world == nullptr) {
        lua_pop(L, 1);
        lua_pushnil(L);
        return;
    }

    lua_rawgetp(L, -1, world.get());
    lua_remove(L, -2);
}

// Returns the body of a body component with `body(component)`, or nil while the body waits for a world or for its node to turn on, or while Lua holds no object of its world.
int Vehicle3DBinding::componentBody(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::optional<haylen::physics3d::Body3D> built = lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().findBody(component);
    if (!built) {
        lua_pushnil(L);
        return 1;
    }

    pushBody(L, *built);
    return 1;
}

// Returns the node whose component built a body with `node(body)`, or nil for a body that the app added itself and for one that is gone.
int Vehicle3DBinding::bodyNode(lua_State* L) {
    const haylen::physics3d::Body3D& body = lua::Userdata::check<ScriptedBody3D>(L, 1).body;
    lua::nodes::NodeBinding::pushNode(L, lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().findNode(body));
    return 1;
}

void Vehicle3DBinding::pushBody(lua_State* L, const haylen::physics3d::Body3D& body) {
    if (!body.isValid()) {
        lua_pushnil(L);
        return;
    }

    if (pushWorldObject(L, body.getWorld())) {
        Physics3DBinding::pushBody(L, -1, body);
        lua_remove(L, -2);
    }
}

void Vehicle3DBinding::pushJoint(lua_State* L, const haylen::physics3d::Joint3D& joint) {
    if (!joint.isValid()) {
        lua_pushnil(L);
        return;
    }

    if (pushWorldObject(L, joint.getWorld())) {
        Joint3DBinding::push(L, -1, joint);
        lua_remove(L, -2);
    }
}

bool Vehicle3DBinding::pushWorldObject(lua_State* L, const haylen::physics3d::PhysicsWorld3D* world) {
    lua_getfield(L, LUA_REGISTRYINDEX, kWorlds);
    const bool held = lua_rawgetp(L, -1, world) != LUA_TNIL;
    lua_remove(L, -2);
    return held;
}

template <float Vehicle3D::Input::* Member> int Vehicle3DBinding::getInput(lua_State* L) {
    lua::Stack::push(L, check(L).getInput().*Member);
    return 1;
}

template <float Vehicle3D::Input::* Member> int Vehicle3DBinding::setInput(lua_State* L) {
    Vehicle3D& vehicle = check(L);
    Vehicle3D::Input input = vehicle.getInput();
    input.*Member = lua::Stack::read<float>(L, 3);
    vehicle.setInput(input);
    return 0;
}

int Vehicle3DBinding::valid(lua_State* L) {
    lua::Stack::push(L, check(L).isValid());
    return 1;
}

int Vehicle3DBinding::built(lua_State* L) {
    lua::Stack::push(L, check(L).getBody().has_value());
    return 1;
}

int Vehicle3DBinding::rpm(lua_State* L) {
    const Vehicle3D& vehicle = check(L);
    if (const haylen::physics3d::WheeledVehicle3D* wheeled = vehicle.getWheeled()) {
        lua::Stack::push(L, wheeled->getEngineRPM());
        return 1;
    }
    if (const haylen::physics3d::TrackedVehicle3D* tracked = vehicle.getTracked()) {
        lua::Stack::push(L, tracked->getEngineRPM());
        return 1;
    }

    lua::Stack::push(L, 0.0F);
    return 1;
}

int Vehicle3DBinding::getGear(lua_State* L) {
    const Vehicle3D& vehicle = check(L);
    const haylen::physics3d::WheeledVehicle3D* wheeled = vehicle.getWheeled();
    const haylen::physics3d::TrackedVehicle3D* tracked = vehicle.getTracked();
    lua_pushinteger(L, wheeled != nullptr ? wheeled->getGear() : tracked != nullptr ? tracked->getGear() : 0);
    return 1;
}

int Vehicle3DBinding::setGear(lua_State* L) {
    const Vehicle3D& vehicle = check(L);
    const auto gear = static_cast<int>(luaL_checkinteger(L, 3));
    if (haylen::physics3d::WheeledVehicle3D* wheeled = vehicle.getWheeled()) {
        wheeled->setGear(gear);
        return 0;
    }
    if (haylen::physics3d::TrackedVehicle3D* tracked = vehicle.getTracked()) {
        tracked->setGear(gear);
        return 0;
    }

    throw std::logic_error("The vehicle has not built yet, so it has no gearbox. Give the world of its tree a physics world with \"physics3d.world\" first.");
}

int Vehicle3DBinding::wheelCount(lua_State* L) {
    const Vehicle3D& vehicle = check(L);
    const haylen::physics3d::WheeledVehicle3D* wheeled = vehicle.getWheeled();
    const haylen::physics3d::TrackedVehicle3D* tracked = vehicle.getTracked();
    const std::size_t count = wheeled != nullptr ? wheeled->getWheelCount() : tracked != nullptr ? tracked->getWheelCount() : 0;
    lua_pushinteger(L, static_cast<lua_Integer>(count));
    return 1;
}

// Returns the state of a wheel with `vehicle:wheel(index)`, as the vehicles of the world hand it out.
int Vehicle3DBinding::wheel(lua_State* L) {
    const Vehicle3D& vehicle = check(L);
    const haylen::physics3d::WheeledVehicle3D* wheeled = vehicle.getWheeled();
    const haylen::physics3d::TrackedVehicle3D* tracked = vehicle.getTracked();
    const std::size_t count = wheeled != nullptr ? wheeled->getWheelCount() : tracked != nullptr ? tracked->getWheelCount() : 0;
    const lua_Integer place = luaL_checkinteger(L, 2);
    luaL_argcheck(L, place >= 1 && static_cast<std::size_t>(place) <= count, 2, "the wheel index is outside the vehicle");
    const auto index = static_cast<std::size_t>(place - 1);
    const haylen::physics3d::VehicleWheelState3D state = wheeled != nullptr ? wheeled->getWheel(index) : tracked->getWheel(index);
    pushWorld(L, vehicle);
    VehicleParts3DBinding::pushWheel(L, -1, state);
    lua_remove(L, -2);
    return 1;
}

int Vehicle3DBinding::body(lua_State* L) {
    const Vehicle3D& vehicle = check(L);
    const std::optional<haylen::physics3d::Body3D> chassis = vehicle.getBody();
    if (!chassis) {
        lua_pushnil(L);
        return 1;
    }

    pushWorld(L, vehicle);
    Physics3DBinding::pushBody(L, -1, *chassis);
    lua_remove(L, -2);
    return 1;
}

} // namespace haylen::lua::physics3d
