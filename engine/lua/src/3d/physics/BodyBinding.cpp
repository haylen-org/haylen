#include "3d/physics/BodyBinding.hpp"

#include <cstddef>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>

#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/Senses3DBinding.hpp"
#include "3d/physics/Vehicle3DBinding.hpp"
#include "3d/physics/WorldBinding.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::Body;

Body& BodyBinding::check(lua_State* L, int index) {
    ScriptedBody3D& scripted = lua::Userdata::check<ScriptedBody3D>(L, index);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the body was destroyed.");
    }

    if (!scripted.body.isValid()) {
        throw std::runtime_error("The 3D physics body was destroyed.");
    }

    return scripted.body;
}

Body::MotionLocks BodyBinding::readLocks(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLockFields});
    Body::MotionLocks locks;
    fields.read("x", locks.x);
    fields.read("y", locks.y);
    fields.read("z", locks.z);
    fields.read("rotationX", locks.rotationX);
    fields.read("rotationY", locks.rotationY);
    fields.read("rotationZ", locks.rotationZ);
    return locks;
}

void BodyBinding::pushLocks(lua_State* L, const Body::MotionLocks& locks) {
    lua_createtable(L, 0, static_cast<int>(kLockFields.size()));
    lua::Stack::push(L, locks.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, locks.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, locks.z);
    lua_setfield(L, -2, "z");
    lua::Stack::push(L, locks.rotationX);
    lua_setfield(L, -2, "rotationX");
    lua::Stack::push(L, locks.rotationY);
    lua_setfield(L, -2, "rotationY");
    lua::Stack::push(L, locks.rotationZ);
    lua_setfield(L, -2, "rotationZ");
}

// The shape is the one option a body needs, and every other option starts from the defaults of `Body::Options`.
Body::Options BodyBinding::readOptions(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kOptionFields});
    Body::Options options;
    lua_getfield(L, index, "shape");
    if (lua_isnil(L, -1)) {
        throw std::runtime_error("A 3D body needs the option \"shape\", such as \"physics3d.newBox({1, 1, 1})\".");
    }

    options.shape = CollisionShape3DBinding::check(L, -1);
    lua_pop(L, 1);
    fields.read("type", options.type);
    fields.read("position", options.position);
    fields.read("rotation", options.rotation);
    fields.read("linearVelocity", options.linearVelocity);
    fields.read("angularVelocity", options.angularVelocity);
    fields.read("motionQuality", options.motionQuality);
    if (lua_getfield(L, index, "locks") != LUA_TNIL) {
        options.locks = readLocks(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    fields.read("mass", options.mass);
    fields.read("inertia", options.inertia);
    fields.read("centerOfMass", options.centerOfMass);
    fields.read("linearDamping", options.linearDamping);
    fields.read("angularDamping", options.angularDamping);
    fields.read("gravityScale", options.gravityScale);
    fields.read("maxLinearSpeed", options.maxLinearSpeed);
    fields.read("maxAngularSpeed", options.maxAngularSpeed);
    fields.read("friction", options.friction);
    fields.read("restitution", options.restitution);
    fields.read("frictionCombine", options.frictionCombine);
    fields.read("restitutionCombine", options.restitutionCombine);
    fields.read("sleepEnabled", options.sleepEnabled);
    fields.read("sensor", options.sensor);
    fields.read("collideWithStatic", options.collideWithStatic);
    fields.read("enhancedInternalEdgeRemoval", options.enhancedInternalEdgeRemoval);
    fields.read("enabled", options.enabled);
    if (lua_getfield(L, index, "category") != LUA_TNIL) {
        options.filter.category = readCategories(L, -1, "a 3D body", "category");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "mask") != LUA_TNIL) {
        options.filter.mask = readCategories(L, -1, "a 3D body", "mask");
    }

    lua_pop(L, 1);
    fields.read("group", options.filter.group);
    fields.read("contactEvents", options.events.contact);
    fields.read("persistEvents", options.events.persist);
    fields.read("hitEvents", options.events.hit);
    fields.read("sensorEvents", options.events.sensor);
    fields.read("sleepEvents", options.events.sleep);
    return options;
}

std::uint32_t BodyBinding::readBits(lua_State* L, int index, std::string_view subject, std::string_view option) {
    if (lua_type(L, index) == LUA_TSTRING) {
        return lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().getCategories().getBit(lua_tostring(L, index));
    }

    int whole = 0;
    const lua_Integer bits = lua_tointegerx(L, index, &whole);
    if (whole == 0 || bits < 0 || bits > static_cast<lua_Integer>(std::numeric_limits<std::uint32_t>::max())) {
        throw std::invalid_argument(std::format("The option \"{}\" of {} takes the names of categories or whole numbers of 32 bits.", option, subject));
    }

    return static_cast<std::uint32_t>(bits);
}

std::uint32_t BodyBinding::readCategories(lua_State* L, int index, std::string_view subject, std::string_view option) {
    const int value = lua_absindex(L, index);
    if (lua_type(L, value) != LUA_TTABLE) {
        return readBits(L, value, subject, option);
    }

    std::uint32_t bits = 0;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, value));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, value, item);
        bits |= readBits(L, -1, subject, option);
        lua_pop(L, 1);
    }

    return bits;
}

template <bool Body::Events::* Field> int BodyBinding::getEvent(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getEvents().*Field);
    return 1;
}

template <bool Body::Events::* Field> int BodyBinding::setEvent(lua_State* L) {
    Body& body = check(L, 1);
    Body::Events events = body.getEvents();
    events.*Field = lua::Stack::read<bool>(L, 3);
    body.setEvents(events);
    return 0;
}

void BodyBinding::pushDataSlot(lua_State* L, std::uint64_t id) {
    lua_getiuservalue(L, 1, 1);
    lua_getiuservalue(L, -1, 1);
    lua_getfield(L, -1, "data");
    lua_replace(L, -3);
    lua_pop(L, 1);
    lua_pushinteger(L, static_cast<lua_Integer>(id));
}

template <int Axis> int BodyBinding::getAxis(lua_State* L) {
    const haylen::math::Vec3 position = check(L, 1).getPosition();
    lua::Stack::push(L, Axis == 0 ? position.x : (Axis == 1 ? position.y : position.z));
    return 1;
}

template <int Axis> int BodyBinding::setAxis(lua_State* L) {
    Body& body = check(L, 1);
    haylen::math::Vec3 position = body.getPosition();
    const float value = lua::Stack::read<float>(L, 3);
    if constexpr (Axis == 0) {
        position.x = value;
    } else if constexpr (Axis == 1) {
        position.y = value;
    } else {
        position.z = value;
    }

    body.setPosition(position);
    return 0;
}

int BodyBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedBody3D>(L, 1).body.isValid());
    return 1;
}

int BodyBinding::getWorld(lua_State* L) {
    static_cast<void>(lua::Userdata::check<ScriptedBody3D>(L, 1));
    lua_getiuservalue(L, 1, 1);
    return 1;
}

int BodyBinding::getLocks(lua_State* L) {
    pushLocks(L, check(L, 1).getMotionLocks());
    return 1;
}

int BodyBinding::setLocks(lua_State* L) {
    Body& body = check(L, 1);
    body.setMotionLocks(readLocks(L, 3));
    return 0;
}

int BodyBinding::getCategory(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L, 1).getFilter().category));
    return 1;
}

int BodyBinding::setCategory(lua_State* L) {
    Body& body = check(L, 1);
    haylen::physics3d::CollisionFilter filter = body.getFilter();
    filter.category = readCategories(L, 3, "a 3D body", "category");
    body.setFilter(filter);
    return 0;
}

int BodyBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L, 1).getFilter().mask));
    return 1;
}

int BodyBinding::setMask(lua_State* L) {
    Body& body = check(L, 1);
    haylen::physics3d::CollisionFilter filter = body.getFilter();
    filter.mask = readCategories(L, 3, "a 3D body", "mask");
    body.setFilter(filter);
    return 0;
}

int BodyBinding::getGroup(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getFilter().group);
    return 1;
}

int BodyBinding::setGroup(lua_State* L) {
    Body& body = check(L, 1);
    haylen::physics3d::CollisionFilter filter = body.getFilter();
    filter.group = lua::Stack::read<int>(L, 3);
    body.setFilter(filter);
    return 0;
}

int BodyBinding::getShape(lua_State* L) {
    CollisionShape3DBinding::push(L, check(L, 1).getShape());
    return 1;
}

int BodyBinding::setShape(lua_State* L) {
    Body& body = check(L, 1);
    body.setShape(CollisionShape3DBinding::check(L, 3));
    return 0;
}

// Gives the body another shape with `replaceShape(shape[, {changed}])`, which wakes only the bodies around the box that holds what changed.
int BodyBinding::replaceShape(lua_State* L) {
    Body& body = check(L, 1);
    const auto shape = CollisionShape3DBinding::check(L, 2);
    std::optional<haylen::math::Box3D> changed;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Options(L, 3, {kReplaceFields}).read("changed", changed);
    }

    if (changed) {
        body.setShape(shape, *changed);
    } else {
        body.setShape(shape);
    }

    return 0;
}

int BodyBinding::getData(lua_State* L) {
    const std::uint64_t id = check(L, 1).getId();
    pushDataSlot(L, id);
    lua_gettable(L, -2);
    return 1;
}

int BodyBinding::setData(lua_State* L) {
    const std::uint64_t id = check(L, 1).getId();
    pushDataSlot(L, id);
    lua_pushvalue(L, 3);
    lua_settable(L, -3);
    return 0;
}

int BodyBinding::getChildCount(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getChildCount());
    return 1;
}

// Teleports the body with `setTransform(position[, rotation])`, keeping its rotation when the call names none.
int BodyBinding::setTransform(lua_State* L) {
    Body& body = check(L, 1);
    const haylen::math::Vec3 position = lua::Stack::read<haylen::math::Vec3>(L, 2);
    const haylen::math::Quat rotation = lua_isnoneornil(L, 3) ? body.getRotation() : lua::Stack::read<haylen::math::Quat>(L, 3);
    body.setTransform({.position = position, .rotation = rotation});
    return 0;
}

// Moves the body to the transform over `seconds` with `moveTo(position, rotation, seconds)`, which carries what it touches.
int BodyBinding::moveTo(lua_State* L) {
    Body& body = check(L, 1);
    body.moveTo({.position = lua::Stack::read<haylen::math::Vec3>(L, 2), .rotation = lua::Stack::read<haylen::math::Quat>(L, 3)}, lua::Stack::read<float>(L, 4));
    return 0;
}

bool BodyBinding::readWake(lua_State* L, int index) {
    bool wake = true;
    if (lua_isnoneornil(L, index)) {
        return wake;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kPushFields});
    fields.read("wake", wake);
    return wake;
}

// Pushes the body with `applyForce(force[, point][, {wake}])`, at the world point when the call names one.
int BodyBinding::applyForce(lua_State* L) {
    Body& body = check(L, 1);
    body.applyForce(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<std::optional<haylen::math::Vec3>>(L, 3), readWake(L, 4));
    return 0;
}

int BodyBinding::applyImpulse(lua_State* L) {
    Body& body = check(L, 1);
    body.applyImpulse(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<std::optional<haylen::math::Vec3>>(L, 3));
    return 0;
}

int BodyBinding::applyTorque(lua_State* L) {
    Body& body = check(L, 1);
    body.applyTorque(lua::Stack::read<haylen::math::Vec3>(L, 2), readWake(L, 3));
    return 0;
}

int BodyBinding::applyAngularImpulse(lua_State* L) {
    Body& body = check(L, 1);
    body.applyAngularImpulse(lua::Stack::read<haylen::math::Vec3>(L, 2));
    return 0;
}

// Floats the body for a step with `applyBuoyancy({surface, normal, buoyancy, linearDrag, angularDrag, flow}, seconds[, {wake}])` and returns whether it floated the body.
int BodyBinding::applyBuoyancy(lua_State* L) {
    Body& body = check(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kWaterFields});
    Body::Water water;
    fields.read("surface", water.surface);
    fields.read("normal", water.normal);
    fields.read("buoyancy", water.buoyancy);
    fields.read("linearDrag", water.linearDrag);
    fields.read("angularDrag", water.angularDrag);
    fields.read("flow", water.flow);
    lua::Stack::push(L, body.applyBuoyancy(water, lua::Stack::read<float>(L, 3), readWake(L, 4)));
    return 1;
}

int BodyBinding::velocityAt(lua_State* L) {
    Body& body = check(L, 1);
    lua::Stack::push(L, body.getVelocityAt(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int BodyBinding::resetMass(lua_State* L) {
    check(L, 1).resetMass();
    return 0;
}

// Adds a child to the own mutable compound of the body with `addChild(shape[, position[, rotation]])` and returns its index.
int BodyBinding::addChild(lua_State* L) {
    Body& body = check(L, 1);
    haylen::physics3d::CollisionShape3D::Child child{.shape = CollisionShape3DBinding::check(L, 2)};
    if (!lua_isnoneornil(L, 3)) {
        child.position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    }

    if (!lua_isnoneornil(L, 4)) {
        child.rotation = lua::Stack::read<haylen::math::Quat>(L, 4);
    }

    lua::Stack::push(L, body.addChild(child) + 1);
    return 1;
}

std::size_t BodyBinding::checkChild(lua_State* L, const Body& body, int index) {
    const lua_Integer child = luaL_checkinteger(L, index);
    const std::size_t count = body.getChildCount();
    if (child < 1 || static_cast<std::size_t>(child) > count) {
        throw std::runtime_error(std::format("The 3D body has no child {}, since its children go from 1 to {}.", child, count));
    }

    return static_cast<std::size_t>(child - 1);
}

int BodyBinding::removeChild(lua_State* L) {
    Body& body = check(L, 1);
    const std::size_t index = checkChild(L, body, 2);
    body.removeChild(index);
    return 0;
}

int BodyBinding::setChildTransform(lua_State* L) {
    Body& body = check(L, 1);
    const std::size_t index = checkChild(L, body, 2);
    body.setChildTransform(index, {.position = lua::Stack::read<haylen::math::Vec3>(L, 3), .rotation = lua::Stack::read<haylen::math::Quat>(L, 4)});
    return 0;
}

// Returns the position and rotation to draw the body at with `renderTransform()`, between its last two steps by the interpolation of the frame clock when its world interpolates.
int BodyBinding::renderTransform(lua_State* L) {
    const Body& body = check(L, 1);
    const haylen::physics3d::World& world = *lua::Userdata::check<ScriptedBody3D>(L, 1).world;
    Body::Transform transform = body.getTransform();
    if (world.isInterpolating()) {
        transform = world.getInterpolatedTransform(body, static_cast<float>(lua::Runtime::getEngine(L).getClock().getInterpolation()));
    }

    lua::Stack::push(L, transform.position);
    lua::Stack::push(L, transform.rotation);
    return 2;
}

int BodyBinding::destroy(lua_State* L) {
    Body& body = lua::Userdata::check<ScriptedBody3D>(L, 1).body;
    if (!body.isValid()) {
        return 0;
    }

    body.destroy();
    lua_getiuservalue(L, 1, 1);
    WorldBinding::releaseDestroyedBodies(L, -1);
    return 0;
}

int BodyBinding::equal(lua_State* L) {
    const ScriptedBody3D* lhs = lua::Userdata::test<ScriptedBody3D>(L, 1);
    const ScriptedBody3D* rhs = lua::Userdata::test<ScriptedBody3D>(L, 2);
    lua_pushboolean(L, lhs != nullptr && rhs != nullptr && lhs->body == rhs->body ? 1 : 0);
    return 1;
}

// The object that C++ reaches by its properties is the body, which keeps its world with it.
lua::RegisteredObjects::Object BodyBinding::findObject(lua_State* L, int index) {
    static_cast<void>(check(L, index));
    const auto scripted = std::make_shared<ScriptedBody3D>(lua::Userdata::check<ScriptedBody3D>(L, index));
    return {.type = &lua::Runtime::getEngine(L).getTypes().get<Body>(), .pointer = std::shared_ptr<void>(scripted, &scripted->body)};
}

HaylenInstance BodyBinding::readObject(lua_State* L, int index) {
    return {.type = lua::Runtime::getEngine(L).getTypes().get<Body>().getId(), .pointer = &lua::Userdata::check<ScriptedBody3D>(L, index).body};
}

void BodyBinding::pushObject(lua_State* L, const void* object) {
    Vehicle3DBinding::pushBody(L, *static_cast<const Body*>(object));
}

void BodyBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedBody3D>(L).function("setTransform", &lua::Binding::native<&setTransform>).function("moveTo", &lua::Binding::native<&moveTo>).function("applyForce", &lua::Binding::native<&applyForce>).function("applyImpulse", &lua::Binding::native<&applyImpulse>).function("applyTorque", &lua::Binding::native<&applyTorque>).function("applyAngularImpulse", &lua::Binding::native<&applyAngularImpulse>).function("applyBuoyancy", &lua::Binding::native<&applyBuoyancy>).function("velocityAt", &lua::Binding::native<&velocityAt>).function("resetMass", &lua::Binding::native<&resetMass>).function("replaceShape", &lua::Binding::native<&replaceShape>).function("addChild", &lua::Binding::native<&addChild>).function("removeChild", &lua::Binding::native<&removeChild>).function("setChildTransform", &lua::Binding::native<&setChildTransform>).function("renderTransform", &lua::Binding::native<&renderTransform>).function("destroy", &lua::Binding::native<&destroy>).function("addSight", &lua::Binding::native<&Senses3DBinding::addSight>).function("addHearing", &lua::Binding::native<&Senses3DBinding::addHearing>).property("valid", &lua::Binding::native<&isValid>).property("world", &lua::Binding::native<&getWorld>).liveAccessor<&ScriptedBody3D::getPosition, &ScriptedBody3D::setPosition>("position").liveAccessor<&ScriptedBody3D::getRotation, &ScriptedBody3D::setRotation>("rotation").liveAccessor<&ScriptedBody3D::getLinearVelocity, &ScriptedBody3D::setLinearVelocity>("linearVelocity").liveAccessor<&ScriptedBody3D::getAngularVelocity, &ScriptedBody3D::setAngularVelocity>("angularVelocity").property("x", &lua::Binding::native<&getAxis<0>>, &lua::Binding::native<&setAxis<0>>).property("y", &lua::Binding::native<&getAxis<1>>, &lua::Binding::native<&setAxis<1>>).property("z", &lua::Binding::native<&getAxis<2>>, &lua::Binding::native<&setAxis<2>>).property("type", &lua::Binding::native<&get<&Body::getType>>, &lua::Binding::native<&set<&Body::setType, Body::Type>>).property("motionQuality", &lua::Binding::native<&get<&Body::getMotionQuality>>, &lua::Binding::native<&set<&Body::setMotionQuality, Body::MotionQuality>>).property("locks", &lua::Binding::native<&getLocks>, &lua::Binding::native<&setLocks>).property("mass", &lua::Binding::native<&get<&Body::getMass>>, &lua::Binding::native<&set<&Body::setMass, float>>).property("inertia", &lua::Binding::native<&get<&Body::getInertia>>, &lua::Binding::native<&set<&Body::setInertia, haylen::math::Vec3>>).property("centerOfMass", &lua::Binding::native<&get<&Body::getCenterOfMass>>, &lua::Binding::native<&set<&Body::setCenterOfMass, haylen::math::Vec3>>).property("worldCenter", &lua::Binding::native<&get<&Body::getWorldCenter>>).property("inverseInertia", &lua::Binding::native<&get<&Body::getInverseInertia>>).property("linearDamping", &lua::Binding::native<&get<&Body::getLinearDamping>>, &lua::Binding::native<&set<&Body::setLinearDamping, float>>).property("angularDamping", &lua::Binding::native<&get<&Body::getAngularDamping>>, &lua::Binding::native<&set<&Body::setAngularDamping, float>>).property("gravityScale", &lua::Binding::native<&get<&Body::getGravityScale>>, &lua::Binding::native<&set<&Body::setGravityScale, float>>).property("maxLinearSpeed", &lua::Binding::native<&get<&Body::getMaxLinearSpeed>>, &lua::Binding::native<&set<&Body::setMaxLinearSpeed, float>>).property("maxAngularSpeed", &lua::Binding::native<&get<&Body::getMaxAngularSpeed>>, &lua::Binding::native<&set<&Body::setMaxAngularSpeed, float>>).property("friction", &lua::Binding::native<&get<&Body::getFriction>>, &lua::Binding::native<&set<&Body::setFriction, float>>).property("restitution", &lua::Binding::native<&get<&Body::getRestitution>>, &lua::Binding::native<&set<&Body::setRestitution, float>>).property("frictionCombine", &lua::Binding::native<&get<&Body::getFrictionCombine>>, &lua::Binding::native<&set<&Body::setFrictionCombine, Body::CombineRule>>).property("restitutionCombine", &lua::Binding::native<&get<&Body::getRestitutionCombine>>, &lua::Binding::native<&set<&Body::setRestitutionCombine, Body::CombineRule>>).property("sleepEnabled", &lua::Binding::native<&get<&Body::isSleepEnabled>>, &lua::Binding::native<&set<&Body::setSleepEnabled, bool>>).property("awake", &lua::Binding::native<&get<&Body::isAwake>>, &lua::Binding::native<&set<&Body::setAwake, bool>>).property("sensor", &lua::Binding::native<&get<&Body::isSensor>>, &lua::Binding::native<&set<&Body::setSensor, bool>>).property("collideWithStatic", &lua::Binding::native<&get<&Body::isCollidingWithStatic>>, &lua::Binding::native<&set<&Body::setCollideWithStatic, bool>>).property("enhancedInternalEdgeRemoval", &lua::Binding::native<&get<&Body::hasEnhancedInternalEdgeRemoval>>, &lua::Binding::native<&set<&Body::setEnhancedInternalEdgeRemoval, bool>>).property("enabled", &lua::Binding::native<&get<&Body::isEnabled>>, &lua::Binding::native<&set<&Body::setEnabled, bool>>).property("category", &lua::Binding::native<&getCategory>, &lua::Binding::native<&setCategory>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).property("group", &lua::Binding::native<&getGroup>, &lua::Binding::native<&setGroup>).property("contactEvents", &lua::Binding::native<&getEvent<&Body::Events::contact>>, &lua::Binding::native<&setEvent<&Body::Events::contact>>).property("persistEvents", &lua::Binding::native<&getEvent<&Body::Events::persist>>, &lua::Binding::native<&setEvent<&Body::Events::persist>>).property("hitEvents", &lua::Binding::native<&getEvent<&Body::Events::hit>>, &lua::Binding::native<&setEvent<&Body::Events::hit>>).property("sensorEvents", &lua::Binding::native<&getEvent<&Body::Events::sensor>>, &lua::Binding::native<&setEvent<&Body::Events::sensor>>).property("sleepEvents", &lua::Binding::native<&getEvent<&Body::Events::sleep>>, &lua::Binding::native<&setEvent<&Body::Events::sleep>>).property("shape", &lua::Binding::native<&getShape>, &lua::Binding::native<&setShape>).property("bounds", &lua::Binding::native<&get<&Body::getBounds>>).property("childCount", &lua::Binding::native<&getChildCount>).property("data", &lua::Binding::native<&getData>, &lua::Binding::native<&setData>).meta("__eq", &lua::Binding::native<&equal>).install();
    lua::RegisteredObjects::add<ScriptedBody3D, Body>(L, kAccess);
}

} // namespace haylen::lua::physics3d
