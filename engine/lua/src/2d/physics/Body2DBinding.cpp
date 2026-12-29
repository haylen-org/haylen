#include "2d/physics/Body2DBinding.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "2d/lighting/Occluder2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/HandleObjects2D.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/PhysicsWorld2DBinding.hpp"
#include "2d/physics/Senses2DBinding.hpp"
#include "haylen/2d/physics/BodyOccluders2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::physics2d {

haylen::physics2d::Body2D& Body2DBinding::check(lua_State* L) {
    ScriptedHandle2D<haylen::physics2d::Body2D>& self = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 1);

    if (self.world->isDestroyed()) {
        throw std::runtime_error("The physics world of the body was destroyed.");
    }

    if (!self.handle.isValid()) {
        throw std::runtime_error("The body was destroyed.");
    }

    return self.handle;
}

void Body2DBinding::pushDataSlot(lua_State* L, std::uint64_t id) {
    lua_getiuservalue(L, 1, 1);
    lua_getiuservalue(L, -1, 1);
    lua_getfield(L, -1, "data");
    lua_replace(L, -3);
    lua_pop(L, 1);
    lua_pushinteger(L, static_cast<lua_Integer>(id));
}

// Reads the trailing options `{wake}` of a force or a torque, which wake the body unless they say otherwise.
haylen::physics2d::Body2D::PushOptions Body2DBinding::readPush(lua_State* L, int index) {
    haylen::physics2d::Body2D::PushOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kPushFields})) {
        fields->read("wake", options.wake);
    }

    return options;
}

std::size_t Body2DBinding::checkChild(lua_State* L, const haylen::physics2d::Body2D& body, int index) {
    const lua_Integer child = luaL_checkinteger(L, index);
    const std::size_t count = body.getChildCount();
    if (child < 1 || static_cast<std::size_t>(child) > count) {
        throw std::runtime_error(std::format("The 2D body has no child {}, since its children go from 1 to {}.", child, count));
    }

    return static_cast<std::size_t>(child - 1);
}

int Body2DBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 1).handle.isValid());
    return 1;
}

int Body2DBinding::getWorld(lua_State* L) {
    static_cast<void>(lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 1));
    lua_getiuservalue(L, 1, 1);
    return 1;
}

int Body2DBinding::getType(lua_State* L) {
    lua::Stack::push(L, check(L).getType());
    return 1;
}

int Body2DBinding::setType(lua_State* L) {
    check(L).setType(lua::Stack::read<haylen::physics2d::Body2D::Type>(L, 3));
    return 0;
}

int Body2DBinding::getX(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().x);
    return 1;
}

int Body2DBinding::setX(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.setTransform({lua::Stack::read<float>(L, 3), body.getPosition().y}, body.getRotation());
    return 0;
}

int Body2DBinding::getY(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().y);
    return 1;
}

int Body2DBinding::setY(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.setTransform({body.getPosition().x, lua::Stack::read<float>(L, 3)}, body.getRotation());
    return 0;
}

int Body2DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition());
    return 1;
}

int Body2DBinding::setPosition(lua_State* L) {
    check(L).setPosition(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Body2DBinding::getRotation(lua_State* L) {
    lua::Stack::push(L, check(L).getRotation());
    return 1;
}

int Body2DBinding::setRotation(lua_State* L) {
    check(L).setRotation(lua::Stack::read<float>(L, 3));
    return 0;
}

int Body2DBinding::getLinearVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getLinearVelocity());
    return 1;
}

int Body2DBinding::setLinearVelocity(lua_State* L) {
    check(L).setLinearVelocity(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Body2DBinding::getAngularVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getAngularVelocity());
    return 1;
}

int Body2DBinding::setAngularVelocity(lua_State* L) {
    check(L).setAngularVelocity(lua::Stack::read<float>(L, 3));
    return 0;
}

int Body2DBinding::getMass(lua_State* L) {
    lua::Stack::push(L, check(L).getMass());
    return 1;
}

int Body2DBinding::setMass(lua_State* L) {
    check(L).setMass(lua::Stack::read<float>(L, 3));
    return 0;
}

int Body2DBinding::getCenterOfMass(lua_State* L) {
    lua::Stack::push(L, check(L).getCenterOfMass());
    return 1;
}

int Body2DBinding::setCenterOfMass(lua_State* L) {
    check(L).setCenterOfMass(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Body2DBinding::getInertia(lua_State* L) {
    lua::Stack::push(L, check(L).getInertia());
    return 1;
}

int Body2DBinding::setInertia(lua_State* L) {
    check(L).setInertia(lua::Stack::read<float>(L, 3));
    return 0;
}

int Body2DBinding::getWorldCenter(lua_State* L) {
    lua::Stack::push(L, check(L).getWorldCenter());
    return 1;
}

int Body2DBinding::isSleepEnabled(lua_State* L) {
    lua::Stack::push(L, check(L).isSleepEnabled());
    return 1;
}

int Body2DBinding::setSleepEnabled(lua_State* L) {
    check(L).setSleepEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Body2DBinding::getSleepVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getSleepVelocity());
    return 1;
}

int Body2DBinding::setSleepVelocity(lua_State* L) {
    check(L).setSleepVelocity(lua::Stack::read<float>(L, 3));
    return 0;
}

int Body2DBinding::isAwake(lua_State* L) {
    lua::Stack::push(L, check(L).isAwake());
    return 1;
}

int Body2DBinding::setAwake(lua_State* L) {
    check(L).setAwake(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Body2DBinding::isEnabled(lua_State* L) {
    lua::Stack::push(L, check(L).isEnabled());
    return 1;
}

int Body2DBinding::setEnabled(lua_State* L) {
    check(L).setEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Body2DBinding::getLinearDamping(lua_State* L) {
    lua::Stack::push(L, check(L).getLinearDamping());
    return 1;
}

int Body2DBinding::setLinearDamping(lua_State* L) {
    check(L).setLinearDamping(lua::Stack::read<float>(L, 3));
    return 0;
}

int Body2DBinding::getAngularDamping(lua_State* L) {
    lua::Stack::push(L, check(L).getAngularDamping());
    return 1;
}

int Body2DBinding::setAngularDamping(lua_State* L) {
    check(L).setAngularDamping(lua::Stack::read<float>(L, 3));
    return 0;
}

int Body2DBinding::getGravityScale(lua_State* L) {
    lua::Stack::push(L, check(L).getGravityScale());
    return 1;
}

int Body2DBinding::setGravityScale(lua_State* L) {
    check(L).setGravityScale(lua::Stack::read<float>(L, 3));
    return 0;
}

haylen::physics2d::Body2D::MotionLocks Body2DBinding::readLocks(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLockFields});
    haylen::physics2d::Body2D::MotionLocks locks;
    fields.read("x", locks.x);
    fields.read("y", locks.y);
    fields.read("rotation", locks.rotation);
    return locks;
}

void Body2DBinding::pushLocks(lua_State* L, const haylen::physics2d::Body2D::MotionLocks& locks) {
    lua_createtable(L, 0, static_cast<int>(kLockFields.size()));
    lua::Stack::push(L, locks.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, locks.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, locks.rotation);
    lua_setfield(L, -2, "rotation");
}

int Body2DBinding::getLocks(lua_State* L) {
    pushLocks(L, check(L).getMotionLocks());
    return 1;
}

int Body2DBinding::setLocks(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.setMotionLocks(readLocks(L, 3));
    return 0;
}

int Body2DBinding::isBullet(lua_State* L) {
    lua::Stack::push(L, check(L).isBullet());
    return 1;
}

int Body2DBinding::setBullet(lua_State* L) {
    check(L).setBullet(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Body2DBinding::getContinuousThreshold(lua_State* L) {
    lua::Stack::push(L, check(L).getContinuousThreshold());
    return 1;
}

int Body2DBinding::setContinuousThreshold(lua_State* L) {
    check(L).setContinuousThreshold(lua::Stack::read<float>(L, 3));
    return 0;
}

int Body2DBinding::getData(lua_State* L) {
    const std::uint64_t id = check(L).getId();
    pushDataSlot(L, id);
    lua_gettable(L, -2);
    return 1;
}

int Body2DBinding::setData(lua_State* L) {
    const std::uint64_t id = check(L).getId();
    pushDataSlot(L, id);
    lua_pushvalue(L, 3);
    lua_settable(L, -3);
    return 0;
}

// Pushes the body with `applyForce(force[, point][, {wake}])`, at the world point when the call names one.
int Body2DBinding::applyForce(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.applyForce(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<std::optional<haylen::math::Vec2>>(L, 3), readPush(L, 4));
    return 0;
}

int Body2DBinding::applyImpulse(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.applyImpulse(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<std::optional<haylen::math::Vec2>>(L, 3));
    return 0;
}

int Body2DBinding::applyTorque(lua_State* L) {
    check(L).applyTorque(lua::Stack::read<float>(L, 2), readPush(L, 3));
    return 0;
}

int Body2DBinding::applyAngularImpulse(lua_State* L) {
    check(L).applyAngularImpulse(lua::Stack::read<float>(L, 2));
    return 0;
}

// Teleports the body with `setTransform(position[, rotation])`, keeping its rotation when the call names none.
int Body2DBinding::setTransform(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 2);
    const float rotation = lua_isnoneornil(L, 3) ? body.getRotation() : lua::Stack::read<float>(L, 3);
    body.setTransform(position, rotation);
    return 0;
}

// Moves a body by velocity to a transform with `moveTo(position[, rotation[, seconds]])`, where the rotation defaults to the current one and the time to one fixed step.
int Body2DBinding::moveTo(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 2);
    const float rotation = lua_isnoneornil(L, 3) ? body.getRotation() : lua::Stack::read<float>(L, 3);
    const auto seconds = lua::Converter<float>::readOr(L, 4, lua::Runtime::getEngine(L).getClock().getFixedStep());
    body.moveTo(position, rotation, seconds);
    return 0;
}

int Body2DBinding::velocityAt(lua_State* L) {
    lua::Stack::push(L, check(L).getVelocityAt(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int Body2DBinding::resetMass(lua_State* L) {
    check(L).resetMass();
    return 0;
}

int Body2DBinding::dropThrough(lua_State* L) {
    check(L).dropThrough(lua::Converter<float>::readOr(L, 2, kDropSeconds));
    return 0;
}

int Body2DBinding::isDroppingThrough(lua_State* L) {
    const haylen::physics2d::Body2D& body = check(L);
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 1).world->isDroppingThrough(body));
    return 1;
}

// Lists the touching contacts as `{first, second, point, normal, speed, points, firstShape, secondShape}`, each read from this body, which is `first`, so the normal points from it toward `second`.
int Body2DBinding::contacts(lua_State* L) {
    const std::vector<haylen::physics2d::ContactEvent2D> found = check(L).getContacts();
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (std::size_t index = 0; index < found.size(); ++index) {
        const haylen::physics2d::ContactEvent2D& contact = found[index];
        Physics2DBinding::pushContact(L, contact);
        lua_pushvalue(L, 1);
        lua_setfield(L, -2, "first");
        Physics2DBinding::push(L, world, contact.second);
        lua_setfield(L, -2, "second");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns the position and the rotation to draw the body at in this frame: blended between the last two steps by the interpolation of the frame clock when its world interpolates, and where the body is otherwise.
int Body2DBinding::renderTransform(lua_State* L) {
    const haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::Body2D::Transform transform{body.getPosition(), body.getRotation()};
    if (body.getWorld()->isInterpolating()) {
        transform = body.getWorld()->getInterpolatedTransform(body, static_cast<float>(lua::Runtime::getEngine(L).getClock().getInterpolation()));
    }

    lua::Stack::push(L, transform.position);
    lua::Stack::push(L, transform.rotation);
    return 2;
}

int Body2DBinding::getShape(lua_State* L) {
    std::shared_ptr<const haylen::physics2d::CollisionShape2D> shape = check(L).getShape();
    if (shape == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    CollisionShape2DBinding::push(L, std::move(shape));
    return 1;
}

int Body2DBinding::setShape(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    if (lua_isnil(L, 3)) {
        body.setShape(nullptr);
        return 0;
    }

    body.setShape(CollisionShape2DBinding::check(L, 3));
    return 0;
}

int Body2DBinding::getChildCount(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(check(L).getChildCount()));
    return 1;
}

// Adds a child with `addChild(shape, {position, rotation, sensor, ...})`, whose material and filter keys give it values of its own, and returns its index.
int Body2DBinding::addChild(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    std::shared_ptr<const haylen::physics2d::CollisionShape2D> shape = CollisionShape2DBinding::check(L, 2);
    haylen::physics2d::CollisionShape2D::Child child{.shape = shape};
    if (!lua_isnoneornil(L, 3)) {
        child = CollisionShape2DBinding::readChild(L, 3, std::move(shape));
    }

    lua::Stack::push(L, static_cast<lua_Integer>(body.addChild(child) + 1));
    return 1;
}

int Body2DBinding::removeChild(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.removeChild(checkChild(L, body, 2));
    return 0;
}

// Takes children out and adds others in one change with `changeChildren(removed, added)`, whose added children are the tables of `newCompound`, and returns the index of the first new one.
int Body2DBinding::changeChildren(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<std::uint32_t> removed;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 2));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, 2, item);
        removed.push_back(static_cast<std::uint32_t>(checkChild(L, body, lua_gettop(L))));
        lua_pop(L, 1);
    }

    std::ranges::sort(removed);
    lua::Stack::push(L, static_cast<lua_Integer>(body.changeChildren(removed, CollisionShape2DBinding::readChildren(L, 3)) + 1));
    return 1;
}

template <float haylen::physics2d::PhysicsMaterial2D::* Field> int Body2DBinding::getMaterial(lua_State* L) {
    lua::Stack::push(L, check(L).getMaterial().*Field);
    return 1;
}

template <float haylen::physics2d::PhysicsMaterial2D::* Field> int Body2DBinding::setMaterial(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::PhysicsMaterial2D material = body.getMaterial();
    material.*Field = lua::Stack::read<float>(L, 3);
    body.setMaterial(material);
    return 0;
}

int Body2DBinding::getOneWay(lua_State* L) {
    const std::optional<haylen::math::Vec2> oneWay = check(L).getMaterial().oneWay;
    if (!oneWay.has_value()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *oneWay);
    return 1;
}

int Body2DBinding::setOneWay(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::PhysicsMaterial2D material = body.getMaterial();
    material.oneWay.reset();
    if (!lua_isnil(L, 3)) {
        material.oneWay = lua::Stack::read<haylen::math::Vec2>(L, 3);
    }

    body.setMaterial(material);
    return 0;
}

int Body2DBinding::getCategory(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(check(L).getFilter().category));
    return 1;
}

int Body2DBinding::setCategory(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::CollisionFilter2D filter = body.getFilter();
    filter.category = CollisionShape2DBinding::readCategories(L, 3, "a 2D body", "category");
    body.setFilter(filter);
    return 0;
}

int Body2DBinding::getMask(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(check(L).getFilter().mask));
    return 1;
}

int Body2DBinding::setMask(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::CollisionFilter2D filter = body.getFilter();
    filter.mask = CollisionShape2DBinding::readCategories(L, 3, "a 2D body", "mask");
    body.setFilter(filter);
    return 0;
}

int Body2DBinding::getGroup(lua_State* L) {
    lua::Stack::push(L, check(L).getFilter().group);
    return 1;
}

int Body2DBinding::setGroup(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::CollisionFilter2D filter = body.getFilter();
    filter.group = lua::Stack::read<int>(L, 3);
    body.setFilter(filter);
    return 0;
}

int Body2DBinding::isSensor(lua_State* L) {
    lua::Stack::push(L, check(L).isSensor());
    return 1;
}

int Body2DBinding::setSensor(lua_State* L) {
    check(L).setSensor(lua::Stack::read<bool>(L, 3));
    return 0;
}

template <bool haylen::physics2d::Body2D::Events::* Field> int Body2DBinding::getEvent(lua_State* L) {
    lua::Stack::push(L, check(L).getEvents().*Field);
    return 1;
}

template <bool haylen::physics2d::Body2D::Events::* Field> int Body2DBinding::setEvent(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::Body2D::Events events = body.getEvents();
    events.*Field = lua::Stack::read<bool>(L, 3);
    body.setEvents(events);
    return 0;
}

int Body2DBinding::getBounds(lua_State* L) {
    lua::Stack::push(L, check(L).getBounds());
    return 1;
}

// Lists the bodies inside the sensor parts of the body now, each once.
int Body2DBinding::overlaps(lua_State* L) {
    const std::vector<haylen::physics2d::Body2D> found = check(L).getOverlaps();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::pushList(L, -1, found);
    return 1;
}

int Body2DBinding::outlines(lua_State* L) {
    const std::vector<haylen::physics2d::Body2D::Outline> found = check(L).getOutlines();
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (std::size_t index = 0; index < found.size(); ++index) {
        CollisionShape2DBinding::pushOutline(L, found[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns the occluders of the shapes of the body with `occluders()`, in the space of the body as it stands now.
int Body2DBinding::occluders(lua_State* L) {
    const haylen::physics2d::Body2D& body = check(L);
    const haylen::physics2d::PhysicsWorld2D& world = *lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 1).world;
    lua::lighting2d::Occluder2DBinding::pushList(L, haylen::physics2d::BodyOccluders2D::build(world, body));
    return 1;
}

int Body2DBinding::destroy(lua_State* L) {
    ScriptedHandle2D<haylen::physics2d::Body2D>& self = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 1);

    if (!self.handle.isValid()) {
        return 0;
    }

    self.handle.destroy();
    lua_getiuservalue(L, 1, 1);
    PhysicsWorld2DBinding::releaseDestroyedBodies(L, -1);
    return 0;
}

// Moves the body to the world at index 2 and returns the body there, carrying its `data` from the table of this world to the table of that one. The senses and the helpers of the body end with it in this world.
int Body2DBinding::moveToWorld(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::PhysicsWorld2D& target = lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, 2);
    const std::uint64_t from = body.getId();
    const haylen::physics2d::Body2D moved = body.moveToWorld(target);

    pushDataSlot(L, from);
    lua_pushvalue(L, -1);
    lua_gettable(L, -3);
    const int value = lua_gettop(L);
    lua_pushvalue(L, -2);
    lua_pushnil(L);
    lua_settable(L, -5);

    lua_getiuservalue(L, 2, 1);
    lua_getfield(L, -1, "data");
    lua_pushinteger(L, static_cast<lua_Integer>(moved.getId()));
    lua_pushvalue(L, value);
    lua_settable(L, -3);

    lua_getiuservalue(L, 1, 1);
    PhysicsWorld2DBinding::releaseDestroyedBodies(L, -1);
    Physics2DBinding::push(L, 2, moved);
    return 1;
}

void Body2DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedHandle2D<haylen::physics2d::Body2D>>(L).function("addChild", &lua::Binding::native<&addChild>).function("removeChild", &lua::Binding::native<&removeChild>).function("changeChildren", &lua::Binding::native<&changeChildren>).function("overlaps", &lua::Binding::native<&overlaps>).function("outlines", &lua::Binding::native<&outlines>).function("occluders", &lua::Binding::native<&occluders>).function("applyForce", &lua::Binding::native<&applyForce>).function("applyImpulse", &lua::Binding::native<&applyImpulse>).function("applyTorque", &lua::Binding::native<&applyTorque>).function("applyAngularImpulse", &lua::Binding::native<&applyAngularImpulse>).function("setTransform", &lua::Binding::native<&setTransform>).function("moveTo", &lua::Binding::native<&moveTo>).function("velocityAt", &lua::Binding::native<&velocityAt>).function("resetMass", &lua::Binding::native<&resetMass>).function("dropThrough", &lua::Binding::native<&dropThrough>).function("contacts", &lua::Binding::native<&contacts>).function("renderTransform", &lua::Binding::native<&renderTransform>).function("destroy", &lua::Binding::native<&destroy>).function("addSight", &lua::Binding::native<&Senses2DBinding::addSight>).function("addHearing", &lua::Binding::native<&Senses2DBinding::addHearing>).function("moveToWorld", &lua::Binding::native<&moveToWorld>).property("valid", &lua::Binding::native<&isValid>).property("world", &lua::Binding::native<&getWorld>).property("type", &lua::Binding::native<&getType>, &lua::Binding::native<&setType>).property("x", &lua::Binding::native<&getX>, &lua::Binding::native<&setX>).property("y", &lua::Binding::native<&getY>, &lua::Binding::native<&setY>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("rotation", &lua::Binding::native<&getRotation>, &lua::Binding::native<&setRotation>).property("linearVelocity", &lua::Binding::native<&getLinearVelocity>, &lua::Binding::native<&setLinearVelocity>).property("angularVelocity", &lua::Binding::native<&getAngularVelocity>, &lua::Binding::native<&setAngularVelocity>).property("mass", &lua::Binding::native<&getMass>, &lua::Binding::native<&setMass>).property("centerOfMass", &lua::Binding::native<&getCenterOfMass>, &lua::Binding::native<&setCenterOfMass>).property("inertia", &lua::Binding::native<&getInertia>, &lua::Binding::native<&setInertia>).property("worldCenter", &lua::Binding::native<&getWorldCenter>).property("sleepEnabled", &lua::Binding::native<&isSleepEnabled>, &lua::Binding::native<&setSleepEnabled>).property("sleepVelocity", &lua::Binding::native<&getSleepVelocity>, &lua::Binding::native<&setSleepVelocity>).property("awake", &lua::Binding::native<&isAwake>, &lua::Binding::native<&setAwake>).property("enabled", &lua::Binding::native<&isEnabled>, &lua::Binding::native<&setEnabled>).property("linearDamping", &lua::Binding::native<&getLinearDamping>, &lua::Binding::native<&setLinearDamping>).property("angularDamping", &lua::Binding::native<&getAngularDamping>, &lua::Binding::native<&setAngularDamping>).property("gravityScale", &lua::Binding::native<&getGravityScale>, &lua::Binding::native<&setGravityScale>).property("locks", &lua::Binding::native<&getLocks>, &lua::Binding::native<&setLocks>).property("droppingThrough", &lua::Binding::native<&isDroppingThrough>).property("bullet", &lua::Binding::native<&isBullet>, &lua::Binding::native<&setBullet>).property("continuousThreshold", &lua::Binding::native<&getContinuousThreshold>, &lua::Binding::native<&setContinuousThreshold>).property("density", &lua::Binding::native<&getMaterial<&haylen::physics2d::PhysicsMaterial2D::density>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::PhysicsMaterial2D::density>>).property("friction", &lua::Binding::native<&getMaterial<&haylen::physics2d::PhysicsMaterial2D::friction>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::PhysicsMaterial2D::friction>>).property("restitution", &lua::Binding::native<&getMaterial<&haylen::physics2d::PhysicsMaterial2D::restitution>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::PhysicsMaterial2D::restitution>>).property("rollingResistance", &lua::Binding::native<&getMaterial<&haylen::physics2d::PhysicsMaterial2D::rollingResistance>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::PhysicsMaterial2D::rollingResistance>>).property("tangentSpeed", &lua::Binding::native<&getMaterial<&haylen::physics2d::PhysicsMaterial2D::tangentSpeed>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::PhysicsMaterial2D::tangentSpeed>>).property("oneWay", &lua::Binding::native<&getOneWay>, &lua::Binding::native<&setOneWay>).property("category", &lua::Binding::native<&getCategory>, &lua::Binding::native<&setCategory>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).property("group", &lua::Binding::native<&getGroup>, &lua::Binding::native<&setGroup>).property("sensor", &lua::Binding::native<&isSensor>, &lua::Binding::native<&setSensor>).property("contactEvents", &lua::Binding::native<&getEvent<&haylen::physics2d::Body2D::Events::contact>>, &lua::Binding::native<&setEvent<&haylen::physics2d::Body2D::Events::contact>>).property("persistEvents", &lua::Binding::native<&getEvent<&haylen::physics2d::Body2D::Events::persist>>, &lua::Binding::native<&setEvent<&haylen::physics2d::Body2D::Events::persist>>).property("hitEvents", &lua::Binding::native<&getEvent<&haylen::physics2d::Body2D::Events::hit>>, &lua::Binding::native<&setEvent<&haylen::physics2d::Body2D::Events::hit>>).property("sensorEvents", &lua::Binding::native<&getEvent<&haylen::physics2d::Body2D::Events::sensor>>, &lua::Binding::native<&setEvent<&haylen::physics2d::Body2D::Events::sensor>>).property("sleepEvents", &lua::Binding::native<&getEvent<&haylen::physics2d::Body2D::Events::sleep>>, &lua::Binding::native<&setEvent<&haylen::physics2d::Body2D::Events::sleep>>).property("shape", &lua::Binding::native<&getShape>, &lua::Binding::native<&setShape>).property("childCount", &lua::Binding::native<&getChildCount>).property("bounds", &lua::Binding::native<&getBounds>).property("data", &lua::Binding::native<&getData>, &lua::Binding::native<&setData>).meta("__eq", &lua::Binding::native<&HandleObjects2D<haylen::physics2d::Body2D>::equal>).install();
    HandleObjects2D<haylen::physics2d::Body2D>::add(L);
}

} // namespace haylen::lua::physics2d
