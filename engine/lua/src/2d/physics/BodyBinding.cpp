#include "2d/physics/BodyBinding.hpp"

#include <format>
#include <memory>
#include <optional>
#include <stdexcept>

#include "2d/lighting/OccluderBinding.hpp"
#include "2d/physics/BodyComponent2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/Senses2DBinding.hpp"
#include "2d/physics/WorldBinding.hpp"
#include "haylen/2d/physics/BodyOccluders2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::physics2d {

haylen::physics2d::Body2D& BodyBinding::check(lua_State* L) {
    ScriptedHandle<haylen::physics2d::Body2D>& self = lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, 1);

    if (self.world->isDestroyed()) {
        throw std::runtime_error("The physics world of the body was destroyed.");
    }

    if (!self.handle.isValid()) {
        throw std::runtime_error("The body was destroyed.");
    }

    return self.handle;
}

void BodyBinding::pushDataSlot(lua_State* L, std::uint64_t id) {
    lua_getiuservalue(L, 1, 1);
    lua_getiuservalue(L, -1, 1);
    lua_getfield(L, -1, "data");
    lua_replace(L, -3);
    lua_pop(L, 1);
    lua_pushinteger(L, static_cast<lua_Integer>(id));
}

// Reads the trailing options `{wake}` of a force or a torque, which wake the body unless they say otherwise.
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

std::size_t BodyBinding::checkChild(lua_State* L, const haylen::physics2d::Body2D& body, int index) {
    const lua_Integer child = luaL_checkinteger(L, index);
    const std::size_t count = body.getChildCount();
    if (child < 1 || static_cast<std::size_t>(child) > count) {
        throw std::runtime_error(std::format("The 2D body has no child {}, since its children go from 1 to {}.", child, count));
    }

    return static_cast<std::size_t>(child - 1);
}

int BodyBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, 1).handle.isValid());
    return 1;
}

int BodyBinding::getWorld(lua_State* L) {
    static_cast<void>(lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, 1));
    lua_getiuservalue(L, 1, 1);
    return 1;
}

int BodyBinding::getType(lua_State* L) {
    lua::Stack::push(L, check(L).getType());
    return 1;
}

int BodyBinding::setType(lua_State* L) {
    check(L).setType(lua::Stack::read<haylen::physics2d::Body2D::Type>(L, 3));
    return 0;
}

int BodyBinding::getX(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().x);
    return 1;
}

int BodyBinding::setX(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.setTransform({lua::Stack::read<float>(L, 3), body.getPosition().y}, body.getRotation());
    return 0;
}

int BodyBinding::getY(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().y);
    return 1;
}

int BodyBinding::setY(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.setTransform({body.getPosition().x, lua::Stack::read<float>(L, 3)}, body.getRotation());
    return 0;
}

int BodyBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition());
    return 1;
}

int BodyBinding::setPosition(lua_State* L) {
    check(L).setPosition(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int BodyBinding::getRotation(lua_State* L) {
    lua::Stack::push(L, check(L).getRotation());
    return 1;
}

int BodyBinding::setRotation(lua_State* L) {
    check(L).setRotation(lua::Stack::read<float>(L, 3));
    return 0;
}

int BodyBinding::getLinearVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getLinearVelocity());
    return 1;
}

int BodyBinding::setLinearVelocity(lua_State* L) {
    check(L).setLinearVelocity(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int BodyBinding::getAngularVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getAngularVelocity());
    return 1;
}

int BodyBinding::setAngularVelocity(lua_State* L) {
    check(L).setAngularVelocity(lua::Stack::read<float>(L, 3));
    return 0;
}

int BodyBinding::getMass(lua_State* L) {
    lua::Stack::push(L, check(L).getMass());
    return 1;
}

int BodyBinding::setMass(lua_State* L) {
    check(L).setMass(lua::Stack::read<float>(L, 3));
    return 0;
}

int BodyBinding::getCenterOfMass(lua_State* L) {
    lua::Stack::push(L, check(L).getCenterOfMass());
    return 1;
}

int BodyBinding::setCenterOfMass(lua_State* L) {
    check(L).setCenterOfMass(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int BodyBinding::getInertia(lua_State* L) {
    lua::Stack::push(L, check(L).getInertia());
    return 1;
}

int BodyBinding::setInertia(lua_State* L) {
    check(L).setInertia(lua::Stack::read<float>(L, 3));
    return 0;
}

int BodyBinding::getWorldCenter(lua_State* L) {
    lua::Stack::push(L, check(L).getWorldCenter());
    return 1;
}

int BodyBinding::isSleepEnabled(lua_State* L) {
    lua::Stack::push(L, check(L).isSleepEnabled());
    return 1;
}

int BodyBinding::setSleepEnabled(lua_State* L) {
    check(L).setSleepEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int BodyBinding::getSleepVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getSleepVelocity());
    return 1;
}

int BodyBinding::setSleepVelocity(lua_State* L) {
    check(L).setSleepVelocity(lua::Stack::read<float>(L, 3));
    return 0;
}

int BodyBinding::isAwake(lua_State* L) {
    lua::Stack::push(L, check(L).isAwake());
    return 1;
}

int BodyBinding::setAwake(lua_State* L) {
    check(L).setAwake(lua::Stack::read<bool>(L, 3));
    return 0;
}

int BodyBinding::isEnabled(lua_State* L) {
    lua::Stack::push(L, check(L).isEnabled());
    return 1;
}

int BodyBinding::setEnabled(lua_State* L) {
    check(L).setEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int BodyBinding::getLinearDamping(lua_State* L) {
    lua::Stack::push(L, check(L).getLinearDamping());
    return 1;
}

int BodyBinding::setLinearDamping(lua_State* L) {
    check(L).setLinearDamping(lua::Stack::read<float>(L, 3));
    return 0;
}

int BodyBinding::getAngularDamping(lua_State* L) {
    lua::Stack::push(L, check(L).getAngularDamping());
    return 1;
}

int BodyBinding::setAngularDamping(lua_State* L) {
    check(L).setAngularDamping(lua::Stack::read<float>(L, 3));
    return 0;
}

int BodyBinding::getGravityScale(lua_State* L) {
    lua::Stack::push(L, check(L).getGravityScale());
    return 1;
}

int BodyBinding::setGravityScale(lua_State* L) {
    check(L).setGravityScale(lua::Stack::read<float>(L, 3));
    return 0;
}

haylen::physics2d::Body2D::MotionLocks BodyBinding::readLocks(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLockFields});
    haylen::physics2d::Body2D::MotionLocks locks;
    fields.read("x", locks.x);
    fields.read("y", locks.y);
    fields.read("rotation", locks.rotation);
    return locks;
}

void BodyBinding::pushLocks(lua_State* L, const haylen::physics2d::Body2D::MotionLocks& locks) {
    lua_createtable(L, 0, static_cast<int>(kLockFields.size()));
    lua::Stack::push(L, locks.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, locks.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, locks.rotation);
    lua_setfield(L, -2, "rotation");
}

int BodyBinding::getLocks(lua_State* L) {
    pushLocks(L, check(L).getMotionLocks());
    return 1;
}

int BodyBinding::setLocks(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.setMotionLocks(readLocks(L, 3));
    return 0;
}

int BodyBinding::isBullet(lua_State* L) {
    lua::Stack::push(L, check(L).isBullet());
    return 1;
}

int BodyBinding::setBullet(lua_State* L) {
    check(L).setBullet(lua::Stack::read<bool>(L, 3));
    return 0;
}

int BodyBinding::getContinuousThreshold(lua_State* L) {
    lua::Stack::push(L, check(L).getContinuousThreshold());
    return 1;
}

int BodyBinding::setContinuousThreshold(lua_State* L) {
    check(L).setContinuousThreshold(lua::Stack::read<float>(L, 3));
    return 0;
}

int BodyBinding::getData(lua_State* L) {
    const std::uint64_t id = check(L).getId();
    pushDataSlot(L, id);
    lua_gettable(L, -2);
    return 1;
}

int BodyBinding::setData(lua_State* L) {
    const std::uint64_t id = check(L).getId();
    pushDataSlot(L, id);
    lua_pushvalue(L, 3);
    lua_settable(L, -3);
    return 0;
}

// Pushes the body with `applyForce(force[, point][, {wake}])`, at the world point when the call names one.
int BodyBinding::applyForce(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.applyForce(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<std::optional<haylen::math::Vec2>>(L, 3), readWake(L, 4));
    return 0;
}

int BodyBinding::applyImpulse(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.applyImpulse(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<std::optional<haylen::math::Vec2>>(L, 3));
    return 0;
}

int BodyBinding::applyTorque(lua_State* L) {
    check(L).applyTorque(lua::Stack::read<float>(L, 2), readWake(L, 3));
    return 0;
}

int BodyBinding::applyAngularImpulse(lua_State* L) {
    check(L).applyAngularImpulse(lua::Stack::read<float>(L, 2));
    return 0;
}

// Teleports the body with `setTransform(position[, rotation])`, keeping its rotation when the call names none.
int BodyBinding::setTransform(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 2);
    const float rotation = lua_isnoneornil(L, 3) ? body.getRotation() : lua::Stack::read<float>(L, 3);
    body.setTransform(position, rotation);
    return 0;
}

// Moves a body by velocity to a transform with `moveTo(position[, rotation[, seconds]])`, where the rotation defaults to the current one and the time to one fixed step.
int BodyBinding::moveTo(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 2);
    const float rotation = lua_isnoneornil(L, 3) ? body.getRotation() : lua::Stack::read<float>(L, 3);
    const auto seconds = lua::Converter<float>::readOr(L, 4, lua::Runtime::getEngine(L).getClock().getFixedStep());
    body.moveTo(position, rotation, seconds);
    return 0;
}

int BodyBinding::velocityAt(lua_State* L) {
    lua::Stack::push(L, check(L).getVelocityAt(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int BodyBinding::resetMass(lua_State* L) {
    check(L).resetMass();
    return 0;
}

int BodyBinding::dropThrough(lua_State* L) {
    check(L).dropThrough(lua::Converter<float>::readOr(L, 2, kDropSeconds));
    return 0;
}

int BodyBinding::isDroppingThrough(lua_State* L) {
    const haylen::physics2d::Body2D& body = check(L);
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, 1).world->isDroppingThrough(body));
    return 1;
}

// Lists the touching contacts as `{first, second, point, normal, speed, points, firstShape, secondShape}`, each read from this body, which is `first`, so the normal points from it toward `second`.
int BodyBinding::contacts(lua_State* L) {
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
int BodyBinding::renderTransform(lua_State* L) {
    const haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::Body2D::Transform transform{body.getPosition(), body.getRotation()};
    if (body.getWorld()->isInterpolating()) {
        transform = body.getWorld()->getInterpolatedTransform(body, static_cast<float>(lua::Runtime::getEngine(L).getClock().getInterpolation()));
    }

    lua::Stack::push(L, transform.position);
    lua::Stack::push(L, transform.rotation);
    return 2;
}

int BodyBinding::getShape(lua_State* L) {
    std::shared_ptr<const haylen::physics2d::CollisionShape2D> shape = check(L).getShape();
    if (shape == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    CollisionShape2DBinding::push(L, std::move(shape));
    return 1;
}

int BodyBinding::setShape(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    if (lua_isnil(L, 3)) {
        body.setShape(nullptr);
        return 0;
    }

    body.setShape(CollisionShape2DBinding::check(L, 3));
    return 0;
}

int BodyBinding::getChildCount(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(check(L).getChildCount()));
    return 1;
}

// Adds a child with `addChild(shape, {position, rotation, sensor, ...})`, whose material and filter keys give it values of its own, and returns its index.
int BodyBinding::addChild(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    std::shared_ptr<const haylen::physics2d::CollisionShape2D> shape = CollisionShape2DBinding::check(L, 2);
    haylen::physics2d::CollisionShape2D::Child child{.shape = shape};
    if (!lua_isnoneornil(L, 3)) {
        child = CollisionShape2DBinding::readChild(L, 3, std::move(shape));
    }

    lua::Stack::push(L, static_cast<lua_Integer>(body.addChild(child) + 1));
    return 1;
}

int BodyBinding::removeChild(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    body.removeChild(checkChild(L, body, 2));
    return 0;
}

template <float haylen::physics2d::Material2D::* Field> int BodyBinding::getMaterial(lua_State* L) {
    lua::Stack::push(L, check(L).getMaterial().*Field);
    return 1;
}

template <float haylen::physics2d::Material2D::* Field> int BodyBinding::setMaterial(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::Material2D material = body.getMaterial();
    material.*Field = lua::Stack::read<float>(L, 3);
    body.setMaterial(material);
    return 0;
}

int BodyBinding::getOneWay(lua_State* L) {
    const std::optional<haylen::math::Vec2> oneWay = check(L).getMaterial().oneWay;
    if (!oneWay.has_value()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *oneWay);
    return 1;
}

int BodyBinding::setOneWay(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::Material2D material = body.getMaterial();
    material.oneWay.reset();
    if (!lua_isnil(L, 3)) {
        material.oneWay = lua::Stack::read<haylen::math::Vec2>(L, 3);
    }

    body.setMaterial(material);
    return 0;
}

int BodyBinding::getCategory(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(check(L).getFilter().category));
    return 1;
}

int BodyBinding::setCategory(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::CollisionFilter2D filter = body.getFilter();
    filter.category = CollisionShape2DBinding::readCategories(L, 3, "a 2D body", "category");
    body.setFilter(filter);
    return 0;
}

int BodyBinding::getMask(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(check(L).getFilter().mask));
    return 1;
}

int BodyBinding::setMask(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::CollisionFilter2D filter = body.getFilter();
    filter.mask = CollisionShape2DBinding::readCategories(L, 3, "a 2D body", "mask");
    body.setFilter(filter);
    return 0;
}

int BodyBinding::getGroup(lua_State* L) {
    lua::Stack::push(L, check(L).getFilter().group);
    return 1;
}

int BodyBinding::setGroup(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::CollisionFilter2D filter = body.getFilter();
    filter.group = lua::Stack::read<int>(L, 3);
    body.setFilter(filter);
    return 0;
}

int BodyBinding::isSensor(lua_State* L) {
    lua::Stack::push(L, check(L).isSensor());
    return 1;
}

int BodyBinding::setSensor(lua_State* L) {
    check(L).setSensor(lua::Stack::read<bool>(L, 3));
    return 0;
}

template <bool haylen::physics2d::Body2D::Events::* Field> int BodyBinding::getEvent(lua_State* L) {
    lua::Stack::push(L, check(L).getEvents().*Field);
    return 1;
}

template <bool haylen::physics2d::Body2D::Events::* Field> int BodyBinding::setEvent(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::Body2D::Events events = body.getEvents();
    events.*Field = lua::Stack::read<bool>(L, 3);
    body.setEvents(events);
    return 0;
}

int BodyBinding::getBounds(lua_State* L) {
    lua::Stack::push(L, check(L).getBounds());
    return 1;
}

// Lists the bodies inside the sensor parts of the body now, each once.
int BodyBinding::overlaps(lua_State* L) {
    const std::vector<haylen::physics2d::Body2D> found = check(L).getOverlaps();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::pushList(L, -1, found);
    return 1;
}

int BodyBinding::outlines(lua_State* L) {
    const std::vector<haylen::physics2d::Body2D::Outline> found = check(L).getOutlines();
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (std::size_t index = 0; index < found.size(); ++index) {
        CollisionShape2DBinding::pushOutline(L, found[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns the occluders of the shapes of the body with `occluders()`, in the space of the body as it stands now.
int BodyBinding::occluders(lua_State* L) {
    const haylen::physics2d::Body2D& body = check(L);
    const haylen::physics2d::World2D& world = *lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, 1).world;
    lua::lighting2d::OccluderBinding::pushList(L, haylen::physics2d::BodyOccluders2D::build(world, body));
    return 1;
}

int BodyBinding::destroy(lua_State* L) {
    ScriptedHandle<haylen::physics2d::Body2D>& self = lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, 1);

    if (!self.handle.isValid()) {
        return 0;
    }

    self.handle.destroy();
    lua_getiuservalue(L, 1, 1);
    WorldBinding::releaseDestroyedBodies(L, -1);
    return 0;
}

// Moves the body to the world at index 2 and returns the body there, carrying its `data` from the table of this world to the table of that one. The senses and the helpers of the body end with it in this world.
int BodyBinding::moveToWorld(lua_State* L) {
    haylen::physics2d::Body2D& body = check(L);
    haylen::physics2d::World2D& target = lua::Userdata::check<haylen::physics2d::World2D>(L, 2);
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
    WorldBinding::releaseDestroyedBodies(L, -1);
    Physics2DBinding::push(L, 2, moved);
    return 1;
}

int BodyBinding::equal(lua_State* L) {
    const auto* first = lua::Userdata::test<ScriptedHandle<haylen::physics2d::Body2D>>(L, 1);
    const auto* second = lua::Userdata::test<ScriptedHandle<haylen::physics2d::Body2D>>(L, 2);
    lua::Stack::push(L, first != nullptr && second != nullptr && first->handle == second->handle);
    return 1;
}

// The object that C++ reaches by its properties is the body, which keeps its world with it.
lua::RegisteredObjects::Object BodyBinding::findObject(lua_State* L, int index) {
    const auto scripted = std::make_shared<ScriptedHandle<haylen::physics2d::Body2D>>(lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, index));
    return {.type = &lua::Runtime::getEngine(L).getTypes().get<haylen::physics2d::Body2D>(), .pointer = std::shared_ptr<void>(scripted, &scripted->handle)};
}

HaylenInstance BodyBinding::readObject(lua_State* L, int index) {
    return {.type = lua::Runtime::getEngine(L).getTypes().get<haylen::physics2d::Body2D>().getId(), .pointer = &lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, index).handle};
}

void BodyBinding::pushObject(lua_State* L, const void* object) {
    BodyComponent2DBinding::pushHandle(L, *static_cast<const haylen::physics2d::Body2D*>(object));
}

void BodyBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedHandle<haylen::physics2d::Body2D>>(L).function("addChild", &lua::Binding::native<&addChild>).function("removeChild", &lua::Binding::native<&removeChild>).function("overlaps", &lua::Binding::native<&overlaps>).function("outlines", &lua::Binding::native<&outlines>).function("occluders", &lua::Binding::native<&occluders>).function("applyForce", &lua::Binding::native<&applyForce>).function("applyImpulse", &lua::Binding::native<&applyImpulse>).function("applyTorque", &lua::Binding::native<&applyTorque>).function("applyAngularImpulse", &lua::Binding::native<&applyAngularImpulse>).function("setTransform", &lua::Binding::native<&setTransform>).function("moveTo", &lua::Binding::native<&moveTo>).function("velocityAt", &lua::Binding::native<&velocityAt>).function("resetMass", &lua::Binding::native<&resetMass>).function("dropThrough", &lua::Binding::native<&dropThrough>).function("contacts", &lua::Binding::native<&contacts>).function("renderTransform", &lua::Binding::native<&renderTransform>).function("destroy", &lua::Binding::native<&destroy>).function("addSight", &lua::Binding::native<&Senses2DBinding::addSight>).function("addHearing", &lua::Binding::native<&Senses2DBinding::addHearing>).function("moveToWorld", &lua::Binding::native<&moveToWorld>).property("valid", &lua::Binding::native<&isValid>).property("world", &lua::Binding::native<&getWorld>).property("type", &lua::Binding::native<&getType>, &lua::Binding::native<&setType>).property("x", &lua::Binding::native<&getX>, &lua::Binding::native<&setX>).property("y", &lua::Binding::native<&getY>, &lua::Binding::native<&setY>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("rotation", &lua::Binding::native<&getRotation>, &lua::Binding::native<&setRotation>).property("linearVelocity", &lua::Binding::native<&getLinearVelocity>, &lua::Binding::native<&setLinearVelocity>).property("angularVelocity", &lua::Binding::native<&getAngularVelocity>, &lua::Binding::native<&setAngularVelocity>).property("mass", &lua::Binding::native<&getMass>, &lua::Binding::native<&setMass>).property("centerOfMass", &lua::Binding::native<&getCenterOfMass>, &lua::Binding::native<&setCenterOfMass>).property("inertia", &lua::Binding::native<&getInertia>, &lua::Binding::native<&setInertia>).property("worldCenter", &lua::Binding::native<&getWorldCenter>).property("sleepEnabled", &lua::Binding::native<&isSleepEnabled>, &lua::Binding::native<&setSleepEnabled>).property("sleepVelocity", &lua::Binding::native<&getSleepVelocity>, &lua::Binding::native<&setSleepVelocity>).property("awake", &lua::Binding::native<&isAwake>, &lua::Binding::native<&setAwake>).property("enabled", &lua::Binding::native<&isEnabled>, &lua::Binding::native<&setEnabled>).property("linearDamping", &lua::Binding::native<&getLinearDamping>, &lua::Binding::native<&setLinearDamping>).property("angularDamping", &lua::Binding::native<&getAngularDamping>, &lua::Binding::native<&setAngularDamping>).property("gravityScale", &lua::Binding::native<&getGravityScale>, &lua::Binding::native<&setGravityScale>).property("locks", &lua::Binding::native<&getLocks>, &lua::Binding::native<&setLocks>).property("droppingThrough", &lua::Binding::native<&isDroppingThrough>).property("bullet", &lua::Binding::native<&isBullet>, &lua::Binding::native<&setBullet>).property("continuousThreshold", &lua::Binding::native<&getContinuousThreshold>, &lua::Binding::native<&setContinuousThreshold>).property("density", &lua::Binding::native<&getMaterial<&haylen::physics2d::Material2D::density>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::Material2D::density>>).property("friction", &lua::Binding::native<&getMaterial<&haylen::physics2d::Material2D::friction>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::Material2D::friction>>).property("restitution", &lua::Binding::native<&getMaterial<&haylen::physics2d::Material2D::restitution>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::Material2D::restitution>>).property("rollingResistance", &lua::Binding::native<&getMaterial<&haylen::physics2d::Material2D::rollingResistance>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::Material2D::rollingResistance>>).property("tangentSpeed", &lua::Binding::native<&getMaterial<&haylen::physics2d::Material2D::tangentSpeed>>, &lua::Binding::native<&setMaterial<&haylen::physics2d::Material2D::tangentSpeed>>).property("oneWay", &lua::Binding::native<&getOneWay>, &lua::Binding::native<&setOneWay>).property("category", &lua::Binding::native<&getCategory>, &lua::Binding::native<&setCategory>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).property("group", &lua::Binding::native<&getGroup>, &lua::Binding::native<&setGroup>).property("sensor", &lua::Binding::native<&isSensor>, &lua::Binding::native<&setSensor>).property("contactEvents", &lua::Binding::native<&getEvent<&haylen::physics2d::Body2D::Events::contact>>, &lua::Binding::native<&setEvent<&haylen::physics2d::Body2D::Events::contact>>).property("hitEvents", &lua::Binding::native<&getEvent<&haylen::physics2d::Body2D::Events::hit>>, &lua::Binding::native<&setEvent<&haylen::physics2d::Body2D::Events::hit>>).property("sensorEvents", &lua::Binding::native<&getEvent<&haylen::physics2d::Body2D::Events::sensor>>, &lua::Binding::native<&setEvent<&haylen::physics2d::Body2D::Events::sensor>>).property("shape", &lua::Binding::native<&getShape>, &lua::Binding::native<&setShape>).property("childCount", &lua::Binding::native<&getChildCount>).property("bounds", &lua::Binding::native<&getBounds>).property("data", &lua::Binding::native<&getData>, &lua::Binding::native<&setData>).meta("__eq", &lua::Binding::native<&equal>).install();
    lua::RegisteredObjects::add<ScriptedHandle<haylen::physics2d::Body2D>, haylen::physics2d::Body2D>(L, kAccess);
}

} // namespace haylen::lua::physics2d
