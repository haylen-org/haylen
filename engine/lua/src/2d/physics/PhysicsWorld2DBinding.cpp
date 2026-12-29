#include "2d/physics/PhysicsWorld2DBinding.hpp"
#include "2d/physics/BodyList2DBinding.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>

#include "2d/physics/Assembly2DBinding.hpp"
#include "2d/physics/Body2DBinding.hpp"
#include "2d/physics/Character2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/ContactRules2DBinding.hpp"
#include "2d/physics/Destruction2DBinding.hpp"
#include "2d/physics/Fluid2DBinding.hpp"
#include "2d/physics/ForceField2DBinding.hpp"
#include "2d/physics/Grabber2DBinding.hpp"
#include "2d/physics/Joint2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/PhysicsWorldQuery2DBinding.hpp"
#include "2d/physics/RigidCharacter2DBinding.hpp"
#include "2d/physics/Senses2DBinding.hpp"
#include "2d/physics/SoundOcclusion2DBinding.hpp"
#include "2d/physics/TileCollision2DBinding.hpp"
#include "2d/physics/Vehicle2DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "physics/BodyValues.hpp"
#include "runtime/KeptObjects.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::physics2d {

haylen::physics2d::PhysicsWorld2D& PhysicsWorld2DBinding::check(lua_State* L) {
    haylen::physics2d::PhysicsWorld2D& world = lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, 1);
    if (world.isDestroyed()) {
        throw std::runtime_error("The physics world was destroyed.");
    }

    return world;
}

void PhysicsWorld2DBinding::resetState(lua_State* L, int index) {
    const int world = lua_absindex(L, index);
    lua_createtable(L, 0, 5);
    lua_newtable(L);
    lua_setfield(L, -2, "data");
    lua::physics::BodyValues::addTo(L);
    lua::Userdata::emplace<lua::ObjectEvents>(L, "2D physics world", std::type_identity<Event>{});
    lua_setfield(L, -2, "events");
    lua::Userdata::emplace<lua::ScriptedStepHooks<haylen::physics2d::PhysicsWorld2D::StepPhase>>(L);
    lua_setfield(L, -2, "stepHooks");
    lua_setiuservalue(L, world, 1);
}

lua::ScriptedStepHooks<haylen::physics2d::PhysicsWorld2D::StepPhase>& PhysicsWorld2DBinding::getStepHooks(lua_State* L, int worldIndex) {
    lua_getiuservalue(L, worldIndex, 1);
    lua_getfield(L, -1, "stepHooks");
    auto& hooks = lua::Userdata::check<lua::ScriptedStepHooks<haylen::physics2d::PhysicsWorld2D::StepPhase>>(L, -1);
    lua_pop(L, 2);
    return hooks;
}

lua::ScriptedStepHooks<haylen::physics2d::PhysicsWorld2D::StepPhase>* PhysicsWorld2DBinding::findStepHooks(lua_State* L, int worldIndex) {
    if (lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, worldIndex).isDestroyed()) {
        return nullptr;
    }

    return &getStepHooks(L, worldIndex);
}

// Adds a hook with `addStepHook(phase, function[, {owner}])`, which receives the time of each step, and returns its connection, which ends with the owner, the default owner or the world.
int PhysicsWorld2DBinding::addStepHook(lua_State* L) {
    static_cast<void>(check(L));
    const auto phase = lua::Stack::read<haylen::physics2d::PhysicsWorld2D::StepPhase>(L, 2);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua::Owners::pushConnection(L, listener, getStepHooks(L, 1).add(phase, listener.function, listener.lifetime));
    return 1;
}

haylen::physics2d::Body2D::Options PhysicsWorld2DBinding::readBodyOptions(lua_State* L, int index) {
    haylen::physics2d::Body2D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kBodyFields, CollisionShape2DBinding::kMaterialFields, CollisionShape2DBinding::kFilterFields});
    fields.read("type", options.type);
    if (lua_getfield(L, index, "shape") != LUA_TNIL) {
        options.shape = CollisionShape2DBinding::check(L, -1);
    }

    lua_pop(L, 1);
    options.material = CollisionShape2DBinding::readMaterial(fields, {});
    options.filter = CollisionShape2DBinding::readFilter(L, index, fields, {});
    fields.read("sensor", options.sensor);
    fields.read("contactEvents", options.events.contact);
    fields.read("persistEvents", options.events.persist);
    fields.read("hitEvents", options.events.hit);
    fields.read("sensorEvents", options.events.sensor);
    fields.read("sleepEvents", options.events.sleep);
    fields.read("position", options.position);
    fields.read("rotation", options.rotation);
    fields.read("linearVelocity", options.linearVelocity);
    fields.read("angularVelocity", options.angularVelocity);
    fields.read("linearDamping", options.linearDamping);
    fields.read("angularDamping", options.angularDamping);
    fields.read("gravityScale", options.gravityScale);
    if (lua_getfield(L, index, "locks") != LUA_TNIL) {
        options.locks = Body2DBinding::readLocks(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    fields.read("bullet", options.bullet);
    fields.read("continuousThreshold", options.continuousThreshold);
    fields.read("fastRotation", options.fastRotation);
    fields.read("sleepEnabled", options.sleepEnabled);
    fields.read("sleepVelocity", options.sleepVelocity);
    return options;
}

void PhysicsWorld2DBinding::pushBodyOrNil(lua_State* L, int worldIndex, const haylen::physics2d::Body2D& body) {
    if (!body.isValid()) {
        lua_pushnil(L);
        return;
    }

    Physics2DBinding::push(L, worldIndex, body);
}

lua::ObjectEvents& PhysicsWorld2DBinding::getEvents(lua_State* L, int worldIndex) {
    lua_getiuservalue(L, worldIndex, 1);
    lua_getfield(L, -1, "events");
    lua::ObjectEvents& events = lua::Userdata::check<lua::ObjectEvents>(L, -1);
    lua_pop(L, 2);
    return events;
}

// Listens with `on(event, listener[, {owner}])` and returns the connection, which ends with the owner, the default owner or the world.
int PhysicsWorld2DBinding::on(lua_State* L) {
    static_cast<void>(check(L));
    getEvents(L, 1).connect(L, 2, 1);
    return 1;
}

// Calls each listener with the first body, the second body and the contact.
void PhysicsWorld2DBinding::dispatchContacts(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics2d::ContactEvent2D>& events) {
    for (const haylen::physics2d::ContactEvent2D& contact : events) {
        Physics2DBinding::pushContact(L, contact);
        pushBodyOrNil(L, worldIndex, contact.first);
        lua_setfield(L, -2, "first");
        pushBodyOrNil(L, worldIndex, contact.second);
        lua_setfield(L, -2, "second");
        getEvents(L, worldIndex).dispatch(L, event, 1);
    }
}

// Calls each listener with the body of the sensor, the visitor and `{sensorShape, visitorShape}`.
void PhysicsWorld2DBinding::dispatchSensors(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics2d::SensorEvent2D>& events) {
    for (const haylen::physics2d::SensorEvent2D& sensed : events) {
        lua_createtable(L, 0, 4);
        pushBodyOrNil(L, worldIndex, sensed.sensor);
        lua_setfield(L, -2, "sensor");
        pushBodyOrNil(L, worldIndex, sensed.visitor);
        lua_setfield(L, -2, "visitor");
        Physics2DBinding::pushChild(L, sensed.sensorShape);
        lua_setfield(L, -2, "sensorShape");
        Physics2DBinding::pushChild(L, sensed.visitorShape);
        lua_setfield(L, -2, "visitorShape");
        getEvents(L, worldIndex).dispatch(L, event, 1);
    }
}

void PhysicsWorld2DBinding::dispatchBodies(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics2d::Body2D>& bodies) {
    for (const haylen::physics2d::Body2D& body : bodies) {
        pushBodyOrNil(L, worldIndex, body);
        getEvents(L, worldIndex).dispatch(L, event, 1);
    }
}

// Calls each listener with the broken joint, which reports `valid == false`, and `{first, second, force, torque}`, where a joint to the world has no `second`.
void PhysicsWorld2DBinding::dispatchJointBreaks(lua_State* L, int worldIndex, const std::vector<haylen::physics2d::PhysicsWorld2D::JointBreak>& breaks) {
    for (const haylen::physics2d::PhysicsWorld2D::JointBreak& broken : breaks) {
        Physics2DBinding::push(L, worldIndex, broken.joint);
        lua_createtable(L, 0, 4);
        pushBodyOrNil(L, worldIndex, broken.first);
        lua_setfield(L, -2, "first");
        if (broken.second) {
            pushBodyOrNil(L, worldIndex, *broken.second);
            lua_setfield(L, -2, "second");
        }

        lua::Stack::push(L, broken.load.force);
        lua_setfield(L, -2, "force");
        lua::Stack::push(L, broken.load.torque);
        lua_setfield(L, -2, "torque");
        getEvents(L, worldIndex).dispatch(L, Event::JointBreak, 2);
    }
}

void PhysicsWorld2DBinding::pushListEntry(lua_State* L, lua_Integer place) {
    if (lua_rawgeti(L, 2, place) == LUA_TTABLE) {
        return;
    }

    lua_pop(L, 1);
    lua_createtable(L, 0, 10);
    lua_pushvalue(L, -1);
    lua_rawseti(L, 2, place);
}

void PhysicsWorld2DBinding::pushDataOf(lua_State* L, int data, const haylen::physics2d::Body2D& body) {
    if (!body.isValid()) {
        lua_pushnil(L);
        return;
    }

    lua_rawgeti(L, data, static_cast<lua_Integer>(body.getId()));
}

// Each table holds `firstData` and `secondData`, the `data` of the two bodies, and the numbers of the contact: `x`, `y`, `normalX`, `normalY` and `speed`. An ended contact reports zeros for the numbers.
int PhysicsWorld2DBinding::readContacts(lua_State* L, const std::vector<haylen::physics2d::ContactEvent2D>& events) {
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_getiuservalue(L, 1, 1);
    lua_getfield(L, -1, "data");
    const int data = lua_gettop(L);

    for (std::size_t index = 0; index < events.size(); ++index) {
        const haylen::physics2d::ContactEvent2D& event = events[index];
        pushListEntry(L, static_cast<lua_Integer>(index + 1));
        pushDataOf(L, data, event.first);
        lua_setfield(L, -2, "firstData");
        pushDataOf(L, data, event.second);
        lua_setfield(L, -2, "secondData");
        Physics2DBinding::setContactNumbers(L, event);
        lua_pop(L, 1);
    }

    lua_pushinteger(L, static_cast<lua_Integer>(events.size()));
    return 1;
}

// Each table holds `sensorData` and `visitorData`, the `data` of the body of the sensor and of the body that entered or left it.
int PhysicsWorld2DBinding::readSensors(lua_State* L, const std::vector<haylen::physics2d::SensorEvent2D>& events) {
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_getiuservalue(L, 1, 1);
    lua_getfield(L, -1, "data");
    const int data = lua_gettop(L);

    for (std::size_t index = 0; index < events.size(); ++index) {
        const haylen::physics2d::SensorEvent2D& event = events[index];
        pushListEntry(L, static_cast<lua_Integer>(index + 1));
        pushDataOf(L, data, event.sensor);
        lua_setfield(L, -2, "sensorData");
        pushDataOf(L, data, event.visitor);
        lua_setfield(L, -2, "visitorData");
        lua_pop(L, 1);
    }

    lua_pushinteger(L, static_cast<lua_Integer>(events.size()));
    return 1;
}

// Reads the contacts that began in the last step into a list with `readContactBegins(list)` and returns their count, one call for every contact.
int PhysicsWorld2DBinding::readContactBegins(lua_State* L) {
    return readContacts(L, check(L).getContactBegins());
}

int PhysicsWorld2DBinding::readContactPersists(lua_State* L) {
    return readContacts(L, check(L).getContactPersists());
}

int PhysicsWorld2DBinding::readContactEnds(lua_State* L) {
    return readContacts(L, check(L).getContactEnds());
}

int PhysicsWorld2DBinding::readHits(lua_State* L) {
    return readContacts(L, check(L).getContactHits());
}

int PhysicsWorld2DBinding::readSensorBegins(lua_State* L) {
    return readSensors(L, check(L).getSensorBegins());
}

int PhysicsWorld2DBinding::readSensorEnds(lua_State* L) {
    return readSensors(L, check(L).getSensorEnds());
}

// Creates a body with `addBody({type, position, rotation, linearVelocity, angularVelocity, linearDamping, angularDamping, gravityScale, locks, bullet, continuousThreshold, fastRotation, sleepEnabled, sleepVelocity})`.
int PhysicsWorld2DBinding::addBody(lua_State* L) {
    haylen::physics2d::PhysicsWorld2D& world = check(L);
    Physics2DBinding::push(L, 1, world.addBody(readBodyOptions(L, 2)));
    return 1;
}

// Joins two bodies with `addJoint(type, first, second, options)`, or holds the first body to the world when `second` is `nil`.
int PhysicsWorld2DBinding::addJoint(lua_State* L) {
    haylen::physics2d::PhysicsWorld2D& world = check(L);
    const auto type = lua::Stack::read<haylen::physics2d::Joint2D::Type>(L, 2);
    const haylen::physics2d::Body2D first = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 3).handle;
    std::optional<haylen::physics2d::Body2D> second;
    if (!lua_isnoneornil(L, 4)) {
        second = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 4).handle;
    }

    Physics2DBinding::push(L, 1, world.addJoint(type, first, second, Joint2DBinding::readOptions(L, 5)));
    return 1;
}

std::span<const haylen::physics2d::Body2D> PhysicsWorld2DBinding::readBodies(lua_State* L, int index) {
    return BodyList2D::read(L, index, 1, "This list of bodies belongs to another 2D physics world.");
}

// Makes a list of bodies of the world with `newBodyList([bodies])`, filled from an array of its bodies.
int PhysicsWorld2DBinding::newBodyList(lua_State* L) {
    static_cast<void>(check(L));
    BodyList2D::push(L, 1, 2);
    return 1;
}

std::span<float> PhysicsWorld2DBinding::readTransformValues(lua_State* L, int index) {
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, index).getValues();
    const lua_Integer first = luaL_optinteger(L, index + 1, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, index + 1, "the first position is outside the buffer");
    return values.subspan(static_cast<std::size_t>(first - 1));
}

bool PhysicsWorld2DBinding::readInterpolated(lua_State* L, int index) {
    bool interpolated = false;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kReadFields})) {
        fields->read("interpolated", interpolated);
    }

    return interpolated;
}

// Copies `x`, `y` and `rotation` of every body of a list of the world into a float buffer with `readTransforms(bodies, buffer[, first[, {interpolated = false}]])`, blended between the last two steps by the interpolation of the frame clock when `interpolated` is `true`.
int PhysicsWorld2DBinding::readTransforms(lua_State* L) {
    const std::span<const haylen::physics2d::Body2D> bodies = readBodies(L, 2);
    std::optional<float> blend;
    if (readInterpolated(L, 5)) {
        blend = static_cast<float>(lua::Runtime::getEngine(L).getClock().getInterpolation());
    }

    check(L).readTransforms(bodies, readTransformValues(L, 3), blend);
    return 0;
}

// Moves every body of a list of the world to the `x`, `y` and `rotation` a float buffer holds with `writeTransforms(bodies, buffer[, first])`.
int PhysicsWorld2DBinding::writeTransforms(lua_State* L) {
    const std::span<const haylen::physics2d::Body2D> bodies = readBodies(L, 2);
    check(L).writeTransforms(bodies, readTransformValues(L, 3));
    return 0;
}

void PhysicsWorld2DBinding::releaseDestroyedBodies(lua_State* L, int worldIndex) {
    const int object = lua_absindex(L, worldIndex);
    haylen::physics2d::PhysicsWorld2D& world = lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, object);
    std::vector<std::uint64_t> destroyed;
    world.takeDestroyedBodies(destroyed);

    // The end of a helper destroys the bodies it owns, which join the list.
    for (std::size_t index = 0; index < destroyed.size(); ++index) {
        lua::Userdata::pushField(L, object, "data");
        lua_pushnil(L);
        lua_rawseti(L, -2, static_cast<lua_Integer>(destroyed[index]));
        lua_pop(L, 1);
        lua::KeptObjects::endPart(L, object, destroyed[index]);
        world.takeDestroyedBodies(destroyed);
    }
}

// Lets go of what belonged to destroyed bodies, runs the step hooks of Lua around the step of the world and then calls the listeners of its events, reading only the events that some listener hears.
int PhysicsWorld2DBinding::step(lua_State* L) {
    haylen::physics2d::PhysicsWorld2D& world = check(L);
    releaseDestroyedBodies(L, 1);
    const auto seconds = lua::Stack::read<float>(L, 2);
    using Hooks = lua::ScriptedStepHooks<haylen::physics2d::PhysicsWorld2D::StepPhase>;
    Hooks::run(L, 1, haylen::physics2d::PhysicsWorld2D::StepPhase::Before, seconds, &findStepHooks);
    if (world.isDestroyed()) {
        return 0;
    }

    world.step(seconds);
    Hooks::run(L, 1, haylen::physics2d::PhysicsWorld2D::StepPhase::After, seconds, &findStepHooks);
    if (world.isDestroyed()) {
        return 0;
    }

    // A listener may step the world again, which replaces its event lists, so every list a listener hears is copied before the first listener runs.
    const lua::ObjectEvents& events = getEvents(L, 1);
    const bool begins = events.isHeard(Event::ContactBegin);
    const bool persists = events.isHeard(Event::ContactPersist);
    const bool ends = events.isHeard(Event::ContactEnd);
    const bool hits = events.isHeard(Event::Hit);
    const bool sensorBegins = events.isHeard(Event::SensorBegin);
    const bool sensorEnds = events.isHeard(Event::SensorEnd);
    const bool wakes = events.isHeard(Event::BodyWake);
    const bool sleeps = events.isHeard(Event::BodySleep);
    const bool breaks = events.isHeard(Event::JointBreak) && !world.getJointBreaks().empty();
    if (!begins && !persists && !ends && !hits && !sensorBegins && !sensorEnds && !wakes && !sleeps && !breaks) {
        Senses2DBinding::dispatch(L, 1);
        return 0;
    }

    const std::vector<haylen::physics2d::ContactEvent2D> beginEvents = begins ? world.getContactBegins() : std::vector<haylen::physics2d::ContactEvent2D>{};
    const std::vector<haylen::physics2d::ContactEvent2D> persistEvents = persists ? world.getContactPersists() : std::vector<haylen::physics2d::ContactEvent2D>{};
    const std::vector<haylen::physics2d::ContactEvent2D> endEvents = ends ? world.getContactEnds() : std::vector<haylen::physics2d::ContactEvent2D>{};
    const std::vector<haylen::physics2d::ContactEvent2D> hitEvents = hits ? world.getContactHits() : std::vector<haylen::physics2d::ContactEvent2D>{};
    const std::vector<haylen::physics2d::SensorEvent2D> sensorBeginEvents = sensorBegins ? world.getSensorBegins() : std::vector<haylen::physics2d::SensorEvent2D>{};
    const std::vector<haylen::physics2d::SensorEvent2D> sensorEndEvents = sensorEnds ? world.getSensorEnds() : std::vector<haylen::physics2d::SensorEvent2D>{};
    const std::vector<haylen::physics2d::Body2D> wokenBodies = wakes ? world.getWokenBodies() : std::vector<haylen::physics2d::Body2D>{};
    const std::vector<haylen::physics2d::Body2D> sleepingBodies = sleeps ? world.getSleepingBodies() : std::vector<haylen::physics2d::Body2D>{};
    const std::vector<haylen::physics2d::PhysicsWorld2D::JointBreak> breakEvents = breaks ? world.getJointBreaks() : std::vector<haylen::physics2d::PhysicsWorld2D::JointBreak>{};

    dispatchContacts(L, 1, Event::ContactBegin, beginEvents);
    dispatchContacts(L, 1, Event::ContactPersist, persistEvents);
    dispatchContacts(L, 1, Event::ContactEnd, endEvents);
    dispatchContacts(L, 1, Event::Hit, hitEvents);
    dispatchSensors(L, 1, Event::SensorBegin, sensorBeginEvents);
    dispatchSensors(L, 1, Event::SensorEnd, sensorEndEvents);
    dispatchBodies(L, 1, Event::BodyWake, wokenBodies);
    dispatchBodies(L, 1, Event::BodySleep, sleepingBodies);
    dispatchJointBreaks(L, 1, breakEvents);
    Senses2DBinding::dispatch(L, 1);
    return 0;
}

int PhysicsWorld2DBinding::wakeAll(lua_State* L) {
    check(L).wakeAll();
    return 0;
}

// Destroys the world at once and lets its helpers, its callbacks and the data of its bodies go, so nothing of it draws, steps or calls back while the collector has not freed the object.
int PhysicsWorld2DBinding::destroy(lua_State* L) {
    lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, 1).destroy();
    lua::KeptObjects::take(L, 1);
    Senses2DBinding::end(L, 1);
    resetState(L, 1);
    return 0;
}

int PhysicsWorld2DBinding::isDestroyed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, 1).isDestroyed());
    return 1;
}

// Returns `{bodies, activeBodies, shapes, contacts, joints, islands, stepMilliseconds, collideMilliseconds, solveMilliseconds, continuousMilliseconds, sleepMilliseconds, hookMilliseconds}`.
int PhysicsWorld2DBinding::stats(lua_State* L) {
    const haylen::physics2d::WorldStats2D stats = check(L).getStats();
    lua_createtable(L, 0, 12);
    // clang-format off
    const auto set = [L](const char* name, auto value) {
        lua::Stack::push(L, value);
        lua_setfield(L, -2, name);
    };
    // clang-format on
    set("bodies", stats.bodies);
    set("activeBodies", stats.activeBodies);
    set("shapes", stats.shapes);
    set("contacts", stats.contacts);
    set("joints", stats.joints);
    set("islands", stats.islands);
    set("stepMilliseconds", stats.stepMilliseconds);
    set("collideMilliseconds", stats.collideMilliseconds);
    set("solveMilliseconds", stats.solveMilliseconds);
    set("continuousMilliseconds", stats.continuousMilliseconds);
    set("sleepMilliseconds", stats.sleepMilliseconds);
    set("hookMilliseconds", stats.hookMilliseconds);
    return 1;
}

// Returns the hash of the whole state of the world with `stateHash()`, as an integer.
int PhysicsWorld2DBinding::stateHash(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).computeStateHash()));
    return 1;
}

int PhysicsWorld2DBinding::debugDraw(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics2d::DebugDraw2D drawing(engine.getService<haylen::graphics2d::Renderer2D>(), *engine.getService<haylen::text::FontLibrary>().getDefaultFont(), lua::TypeConverter2D::readDrawOrder(L, 2));
    check(L).debugDraw(drawing.getClient());
    return 0;
}

int PhysicsWorld2DBinding::getGravity(lua_State* L) {
    lua::Stack::push(L, check(L).getGravity());
    return 1;
}

int PhysicsWorld2DBinding::setGravity(lua_State* L) {
    check(L).setGravity(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::getBackend(lua_State* L) {
    lua::Stack::push(L, check(L).getBackendName());
    return 1;
}

int PhysicsWorld2DBinding::getCapabilities(lua_State* L) {
    Physics2DBinding::pushCapabilities(L, check(L).getCapabilities());
    return 1;
}

int PhysicsWorld2DBinding::getBodyCount(lua_State* L) {
    lua::Stack::push(L, check(L).getBodyCount());
    return 1;
}

int PhysicsWorld2DBinding::getActiveBodyCount(lua_State* L) {
    lua::Stack::push(L, check(L).getActiveBodyCount());
    return 1;
}

int PhysicsWorld2DBinding::getPixelsPerMeter(lua_State* L) {
    lua::Stack::push(L, check(L).getPixelsPerMeter());
    return 1;
}

int PhysicsWorld2DBinding::getThreads(lua_State* L) {
    lua::Stack::push(L, check(L).getThreads());
    return 1;
}

int PhysicsWorld2DBinding::isInterpolating(lua_State* L) {
    lua::Stack::push(L, check(L).isInterpolating());
    return 1;
}

int PhysicsWorld2DBinding::getSubSteps(lua_State* L) {
    lua::Stack::push(L, check(L).getSubSteps());
    return 1;
}

int PhysicsWorld2DBinding::setSubSteps(lua_State* L) {
    check(L).setSubSteps(lua::Stack::read<int>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::isContinuous(lua_State* L) {
    lua::Stack::push(L, check(L).isContinuousEnabled());
    return 1;
}

int PhysicsWorld2DBinding::setContinuous(lua_State* L) {
    check(L).setContinuousEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::isSleepEnabled(lua_State* L) {
    lua::Stack::push(L, check(L).isSleepEnabled());
    return 1;
}

int PhysicsWorld2DBinding::setSleepEnabled(lua_State* L) {
    check(L).setSleepEnabled(lua::Stack::read<bool>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::getMaxLinearSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getMaxLinearSpeed());
    return 1;
}

int PhysicsWorld2DBinding::setMaxLinearSpeed(lua_State* L) {
    check(L).setMaxLinearSpeed(lua::Stack::read<float>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::getContactHertz(lua_State* L) {
    lua::Stack::push(L, check(L).getContactHertz());
    return 1;
}

int PhysicsWorld2DBinding::setContactHertz(lua_State* L) {
    check(L).setContactHertz(lua::Stack::read<float>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::getContactDampingRatio(lua_State* L) {
    lua::Stack::push(L, check(L).getContactDampingRatio());
    return 1;
}

int PhysicsWorld2DBinding::setContactDampingRatio(lua_State* L) {
    check(L).setContactDampingRatio(lua::Stack::read<float>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::getContactPushSpeed(lua_State* L) {
    lua::Stack::push(L, check(L).getContactPushSpeed());
    return 1;
}

int PhysicsWorld2DBinding::setContactPushSpeed(lua_State* L) {
    check(L).setContactPushSpeed(lua::Stack::read<float>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::getRestitutionThreshold(lua_State* L) {
    lua::Stack::push(L, check(L).getRestitutionThreshold());
    return 1;
}

int PhysicsWorld2DBinding::setRestitutionThreshold(lua_State* L) {
    check(L).setRestitutionThreshold(lua::Stack::read<float>(L, 3));
    return 0;
}

int PhysicsWorld2DBinding::getHitThreshold(lua_State* L) {
    lua::Stack::push(L, check(L).getHitThreshold());
    return 1;
}

int PhysicsWorld2DBinding::setHitThreshold(lua_State* L) {
    check(L).setHitThreshold(lua::Stack::read<float>(L, 3));
    return 0;
}

void PhysicsWorld2DBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::ScriptedStepHooks<haylen::physics2d::PhysicsWorld2D::StepPhase>>(L).install();
    lua::ClassBuilder<haylen::physics2d::PhysicsWorld2D>(L).function("addBody", &lua::Binding::native<&addBody>).function("addJoint", &lua::Binding::native<&addJoint>).function("step", &lua::Binding::native<&step>).function("on", &lua::Binding::native<&on>).function("addStepHook", &lua::Binding::native<&addStepHook>).function("wakeAll", &lua::Binding::native<&wakeAll>).function("destroy", &lua::Binding::native<&destroy>).property("destroyed", &lua::Binding::native<&isDestroyed>).function("stats", &lua::Binding::native<&stats>).function("stateHash", &lua::Binding::native<&stateHash>).function("newBodyList", &lua::Binding::native<&newBodyList>).function("readTransforms", &lua::Binding::native<&readTransforms>).function("readContactBegins", &lua::Binding::native<&readContactBegins>).function("readContactPersists", &lua::Binding::native<&readContactPersists>).function("readContactEnds", &lua::Binding::native<&readContactEnds>).function("readHits", &lua::Binding::native<&readHits>).function("readSensorBegins", &lua::Binding::native<&readSensorBegins>).function("readSensorEnds", &lua::Binding::native<&readSensorEnds>).function("writeTransforms", &lua::Binding::native<&writeTransforms>).function("raycast", &lua::Binding::native<&PhysicsWorldQuery2DBinding::raycast>).function("raycastAny", &lua::Binding::native<&PhysicsWorldQuery2DBinding::raycastAny>).function("raycastAll", &lua::Binding::native<&PhysicsWorldQuery2DBinding::raycastAll>).function("castShape", &lua::Binding::native<&PhysicsWorldQuery2DBinding::castShape>).function("castShapeAny", &lua::Binding::native<&PhysicsWorldQuery2DBinding::castShapeAny>).function("castShapeAll", &lua::Binding::native<&PhysicsWorldQuery2DBinding::castShapeAll>).function("overlapShape", &lua::Binding::native<&PhysicsWorldQuery2DBinding::overlapShape>).function("queryPoint", &lua::Binding::native<&PhysicsWorldQuery2DBinding::queryPoint>).function("queryCircle", &lua::Binding::native<&PhysicsWorldQuery2DBinding::queryCircle>).function("queryRect", &lua::Binding::native<&PhysicsWorldQuery2DBinding::queryRect>).function("pick", &lua::Binding::native<&PhysicsWorldQuery2DBinding::pick>).function("bounceRay", &lua::Binding::native<&PhysicsWorldQuery2DBinding::bounceRay>).function("rayFan", &lua::Binding::native<&PhysicsWorldQuery2DBinding::rayFan>).function("raycastBatch", &lua::Binding::native<&PhysicsWorldQuery2DBinding::raycastBatch>).function("raycastBatchAsync", &lua::Binding::native<&PhysicsWorldQuery2DBinding::raycastBatchAsync>).function("predictPath", &lua::Binding::native<&PhysicsWorldQuery2DBinding::predictPath>).function("debugDrawRays", &lua::Binding::native<&PhysicsWorldQuery2DBinding::debugDrawRays>).property("debugRays", &lua::Binding::native<&PhysicsWorldQuery2DBinding::isDebuggingRays>, &lua::Binding::native<&PhysicsWorldQuery2DBinding::setDebuggingRays>).function("debugDraw", &lua::Binding::native<&debugDraw>).function("addCharacter", &lua::Binding::native<&Character2DBinding::addCharacter>).function("addRigidCharacter", &lua::Binding::native<&RigidCharacter2DBinding::addRigidCharacter>).function("addRope", &lua::Binding::native<&Assembly2DBinding::addRope>).function("addBridge", &lua::Binding::native<&Assembly2DBinding::addBridge>).function("addRagdoll", &lua::Binding::native<&Assembly2DBinding::addRagdoll>).function("addVehicle", &lua::Binding::native<&Vehicle2DBinding::addVehicle>).function("addTopDownVehicle", &lua::Binding::native<&Vehicle2DBinding::addTopDownVehicle>).function("addGrabber", &lua::Binding::native<&Grabber2DBinding::addGrabber>).function("addSoundOcclusion", &lua::Binding::native<&SoundOcclusion2DBinding::addSoundOcclusion>).function("addForceField", &lua::Binding::native<&ForceField2DBinding::addForceField>).function("explode", &lua::Binding::native<&Destruction2DBinding::explode>).function("addTerrain", &lua::Binding::native<&Destruction2DBinding::addTerrain>).function("addFluid", &lua::Binding::native<&Fluid2DBinding::addFluid>).function("addTileCollision", &lua::Binding::native<&TileCollision2DBinding::addTileCollision>).function("reportNoise", &lua::Binding::native<&Senses2DBinding::reportNoise>).property("gravity", &lua::Binding::native<&getGravity>, &lua::Binding::native<&setGravity>).property("contactRules", &lua::Binding::native<&ContactRules2DBinding::getContactRules>, &lua::Binding::native<&ContactRules2DBinding::setContactRules>).property("backend", &lua::Binding::native<&getBackend>).property("capabilities", &lua::Binding::native<&getCapabilities>).property("bodyCount", &lua::Binding::native<&getBodyCount>).property("activeBodyCount", &lua::Binding::native<&getActiveBodyCount>).property("pixelsPerMeter", &lua::Binding::native<&getPixelsPerMeter>).property("threads", &lua::Binding::native<&getThreads>).property("interpolate", &lua::Binding::native<&isInterpolating>).property("subSteps", &lua::Binding::native<&getSubSteps>, &lua::Binding::native<&setSubSteps>).property("continuous", &lua::Binding::native<&isContinuous>, &lua::Binding::native<&setContinuous>).property("sleepEnabled", &lua::Binding::native<&isSleepEnabled>, &lua::Binding::native<&setSleepEnabled>).property("maxLinearSpeed", &lua::Binding::native<&getMaxLinearSpeed>, &lua::Binding::native<&setMaxLinearSpeed>).property("contactHertz", &lua::Binding::native<&getContactHertz>, &lua::Binding::native<&setContactHertz>).property("contactDampingRatio", &lua::Binding::native<&getContactDampingRatio>, &lua::Binding::native<&setContactDampingRatio>).property("contactPushSpeed", &lua::Binding::native<&getContactPushSpeed>, &lua::Binding::native<&setContactPushSpeed>).property("restitutionThreshold", &lua::Binding::native<&getRestitutionThreshold>, &lua::Binding::native<&setRestitutionThreshold>).property("hitThreshold", &lua::Binding::native<&getHitThreshold>, &lua::Binding::native<&setHitThreshold>).install();
    lua::SnapshotSubjects::add<haylen::physics2d::PhysicsWorld2D>(L);
}

} // namespace haylen::lua::physics2d
