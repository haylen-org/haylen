#include "3d/physics/PhysicsWorld3DBinding.hpp"
#include "3d/physics/Articulation3DBinding.hpp"
#include "3d/physics/Chain3DBinding.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

#include "3d/physics/Boat3DBinding.hpp"
#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/BodyList3DBinding.hpp"
#include "3d/physics/Cast3DBinding.hpp"
#include "3d/physics/Character3DBinding.hpp"
#include "3d/physics/ContactRules3DBinding.hpp"
#include "3d/physics/ForceField3DBinding.hpp"
#include "3d/physics/Fracture3DBinding.hpp"
#include "3d/physics/GltfPhysics3DBinding.hpp"
#include "3d/physics/Grabber3DBinding.hpp"
#include "3d/physics/Joint3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/PhysicsWorldQuery3DBinding.hpp"
#include "3d/physics/Ragdoll3DBinding.hpp"
#include "3d/physics/RigidCharacter3DBinding.hpp"
#include "3d/physics/Senses3DBinding.hpp"
#include "3d/physics/SoftBody3DBinding.hpp"
#include "3d/physics/SoundOcclusion3DBinding.hpp"
#include "3d/physics/TrackedVehicle3DBinding.hpp"
#include "3d/physics/WheeledVehicle3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/physics/WorldStats3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "physics/BodyValues.hpp"
#include "runtime/KeptObjects.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::PhysicsWorld3D;
using haylen::physics3d::WorldSettings3D;

PhysicsWorld3D& PhysicsWorld3DBinding::check(lua_State* L) {
    PhysicsWorld3D& world = lua::Userdata::check<PhysicsWorld3D>(L, 1);
    if (world.isDestroyed()) {
        throw std::runtime_error("The 3D physics world was destroyed.");
    }

    return world;
}

void PhysicsWorld3DBinding::resetState(lua_State* L, int index) {
    const int world = lua_absindex(L, index);
    lua_createtable(L, 0, 5);
    lua_newtable(L);
    lua_setfield(L, -2, "data");
    lua::physics::BodyValues::addTo(L);
    lua::Userdata::emplace<lua::ObjectEvents>(L, "3D physics world", std::type_identity<Event>{});
    lua_setfield(L, -2, "events");
    lua::Userdata::emplace<lua::ScriptedStepHooks<PhysicsWorld3D::StepPhase>>(L);
    lua_setfield(L, -2, "stepHooks");
    lua_setiuservalue(L, world, 1);
}

lua::ScriptedStepHooks<PhysicsWorld3D::StepPhase>& PhysicsWorld3DBinding::getStepHooks(lua_State* L, int worldIndex) {
    lua_getiuservalue(L, worldIndex, 1);
    lua_getfield(L, -1, "stepHooks");
    auto& hooks = lua::Userdata::check<lua::ScriptedStepHooks<PhysicsWorld3D::StepPhase>>(L, -1);
    lua_pop(L, 2);
    return hooks;
}

lua::ScriptedStepHooks<PhysicsWorld3D::StepPhase>* PhysicsWorld3DBinding::findStepHooks(lua_State* L, int worldIndex) {
    if (lua::Userdata::check<PhysicsWorld3D>(L, worldIndex).isDestroyed()) {
        return nullptr;
    }

    return &getStepHooks(L, worldIndex);
}

// Adds a hook with `addStepHook(phase, function[, {owner}])`, which receives the time of each step, and returns its connection, which ends with the owner, the default owner or the world.
int PhysicsWorld3DBinding::addStepHook(lua_State* L) {
    static_cast<void>(check(L));
    const auto phase = lua::Stack::read<PhysicsWorld3D::StepPhase>(L, 2);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua::Owners::pushConnection(L, listener, getStepHooks(L, 1).add(phase, listener.function, listener.lifetime));
    return 1;
}

void PhysicsWorld3DBinding::releaseDestroyedBodies(lua_State* L, int worldIndex) {
    const int object = lua_absindex(L, worldIndex);
    PhysicsWorld3D& world = lua::Userdata::check<PhysicsWorld3D>(L, object);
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

// Lets go of what belonged to destroyed bodies and advances the world by a time in seconds with `step(seconds)`.
int PhysicsWorld3DBinding::step(lua_State* L) {
    static_cast<void>(check(L));
    releaseDestroyedBodies(L, 1);
    const auto seconds = lua::Stack::read<float>(L, 2);
    PhysicsWorld3D::checkStepTime(seconds);
    lua::ScriptedStepHooks<PhysicsWorld3D::StepPhase>::run(L, 1, PhysicsWorld3D::StepPhase::Before, seconds, &findStepHooks);
    PhysicsWorld3D& world = lua::Userdata::check<PhysicsWorld3D>(L, 1);
    if (world.isDestroyed()) {
        return 0;
    }

    world.step(seconds);
    lua::ScriptedStepHooks<PhysicsWorld3D::StepPhase>::run(L, 1, PhysicsWorld3D::StepPhase::After, seconds, &findStepHooks);
    dispatchEvents(L, 1);
    Senses3DBinding::dispatch(L, 1);
    return 0;
}

lua::ObjectEvents& PhysicsWorld3DBinding::getEvents(lua_State* L, int worldIndex) {
    lua_getiuservalue(L, worldIndex, 1);
    lua_getfield(L, -1, "events");
    lua::ObjectEvents& events = lua::Userdata::check<lua::ObjectEvents>(L, -1);
    lua_pop(L, 2);
    return events;
}

// Listens with `on(event, listener[, {owner}])` and returns the connection, which ends with the owner, the default owner or the world.
int PhysicsWorld3DBinding::on(lua_State* L) {
    static_cast<void>(check(L));
    getEvents(L, 1).connect(L, 2, 1);
    return 1;
}

void PhysicsWorld3DBinding::pushBodyOrNil(lua_State* L, int worldIndex, const haylen::physics3d::Body3D& body) {
    if (!body.isValid()) {
        lua_pushnil(L);
        return;
    }

    Physics3DBinding::pushBody(L, worldIndex, body);
}

// Pushes `{point, normal, speed, tangentImpulse, points}`, whose `point` is the first point of the contact, or `nil` without points.
void PhysicsWorld3DBinding::pushContact(lua_State* L, const haylen::physics3d::ContactEvent3D& contact) {
    lua_createtable(L, 0, 7);
    if (contact.pointCount > 0) {
        lua::Stack::push(L, contact.points[0].point);
        lua_setfield(L, -2, "point");
    }

    lua::Stack::push(L, contact.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, contact.speed);
    lua_setfield(L, -2, "speed");
    lua::Stack::push(L, contact.tangentImpulse);
    lua_setfield(L, -2, "tangentImpulse");
    lua_createtable(L, static_cast<int>(contact.pointCount), 0);
    for (std::size_t index = 0; index < contact.pointCount; ++index) {
        const haylen::physics3d::ContactPoint3D& point = contact.points[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, point.point);
        lua_setfield(L, -2, "point");
        lua::Stack::push(L, point.separation);
        lua_setfield(L, -2, "separation");
        lua::Stack::push(L, point.normalImpulse);
        lua_setfield(L, -2, "normalImpulse");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "points");
}

void PhysicsWorld3DBinding::dispatchContacts(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::ContactEvent3D>& events) {
    if (events.empty() || !getEvents(L, worldIndex).isHeard(event)) {
        return;
    }

    const std::vector<haylen::physics3d::ContactEvent3D> copies = events;
    for (const haylen::physics3d::ContactEvent3D& contact : copies) {
        pushContact(L, contact);
        pushBodyOrNil(L, worldIndex, contact.first);
        lua_setfield(L, -2, "first");
        pushBodyOrNil(L, worldIndex, contact.second);
        lua_setfield(L, -2, "second");
        getEvents(L, worldIndex).dispatch(L, event, 1);
    }
}

void PhysicsWorld3DBinding::dispatchSensors(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::SensorEvent3D>& events) {
    if (events.empty() || !getEvents(L, worldIndex).isHeard(event)) {
        return;
    }

    const std::vector<haylen::physics3d::SensorEvent3D> copies = events;
    for (const haylen::physics3d::SensorEvent3D& sensed : copies) {
        lua_createtable(L, 0, 2);
        pushBodyOrNil(L, worldIndex, sensed.sensor);
        lua_setfield(L, -2, "sensor");
        pushBodyOrNil(L, worldIndex, sensed.visitor);
        lua_setfield(L, -2, "visitor");
        getEvents(L, worldIndex).dispatch(L, event, 1);
    }
}

void PhysicsWorld3DBinding::dispatchBodies(lua_State* L, int worldIndex, Event event, const std::vector<haylen::physics3d::Body3D>& bodies) {
    if (bodies.empty() || !getEvents(L, worldIndex).isHeard(event)) {
        return;
    }

    const std::vector<haylen::physics3d::Body3D> copies = bodies;
    for (const haylen::physics3d::Body3D& body : copies) {
        pushBodyOrNil(L, worldIndex, body);
        getEvents(L, worldIndex).dispatch(L, event, 1);
    }
}

void PhysicsWorld3DBinding::dispatchEvents(lua_State* L, int worldIndex) {
    const PhysicsWorld3D& world = lua::Userdata::check<PhysicsWorld3D>(L, worldIndex);
    if (world.isDestroyed()) {
        return;
    }

    dispatchContacts(L, worldIndex, Event::ContactBegin, world.getContactBegins());
    dispatchContacts(L, worldIndex, Event::ContactPersist, world.getContactPersists());
    dispatchContacts(L, worldIndex, Event::ContactEnd, world.getContactEnds());
    dispatchContacts(L, worldIndex, Event::Hit, world.getContactHits());
    dispatchSensors(L, worldIndex, Event::SensorBegin, world.getSensorBegins());
    dispatchSensors(L, worldIndex, Event::SensorEnd, world.getSensorEnds());
    dispatchBodies(L, worldIndex, Event::BodyWake, world.getWokenBodies());
    dispatchBodies(L, worldIndex, Event::BodySleep, world.getSleepingBodies());
    dispatchJointBreaks(L, worldIndex);
}

void PhysicsWorld3DBinding::dispatchJointBreaks(lua_State* L, int worldIndex) {
    const PhysicsWorld3D& world = lua::Userdata::check<PhysicsWorld3D>(L, worldIndex);
    if (world.isDestroyed() || world.getJointBreaks().empty() || !getEvents(L, worldIndex).isHeard(Event::JointBreak)) {
        return;
    }

    const std::vector<PhysicsWorld3D::JointBreak> breaks = world.getJointBreaks();
    for (const PhysicsWorld3D::JointBreak& broken : breaks) {
        Joint3DBinding::push(L, worldIndex, broken.joint);
        lua_createtable(L, 0, 4);
        Physics3DBinding::pushBody(L, worldIndex, broken.first);
        lua_setfield(L, -2, "first");
        if (broken.second) {
            Physics3DBinding::pushBody(L, worldIndex, *broken.second);
            lua_setfield(L, -2, "second");
        }

        lua::Stack::push(L, broken.load.force);
        lua_setfield(L, -2, "force");
        lua::Stack::push(L, broken.load.torque);
        lua_setfield(L, -2, "torque");
        getEvents(L, worldIndex).dispatch(L, Event::JointBreak, 2);
    }
}

// Makes a joint with `addJoint(type, first, second, options)`, where `second` is `nil` for a joint that holds its body to the world.
int PhysicsWorld3DBinding::addJoint(lua_State* L) {
    PhysicsWorld3D& world = check(L);
    const auto type = lua::Stack::read<haylen::physics3d::Joint3D::Type>(L, 2);
    const haylen::physics3d::Body3D first = lua::Userdata::check<ScriptedBody3D>(L, 3).body;
    std::optional<haylen::physics3d::Body3D> second;
    if (!lua_isnil(L, 4)) {
        second = lua::Userdata::check<ScriptedBody3D>(L, 4).body;
    }

    const haylen::physics3d::Joint3D joint = world.addJoint(type, first, second, Joint3DBinding::readOptions(L, 5));
    Joint3DBinding::push(L, 1, joint);
    return 1;
}

// Makes a body with `addBody({shape, ...})`.
int PhysicsWorld3DBinding::addBody(lua_State* L) {
    PhysicsWorld3D& world = check(L);
    const haylen::physics3d::Body3D body = world.addBody(Body3DBinding::readOptions(L, 2));
    Physics3DBinding::pushBody(L, 1, body);
    return 1;
}

std::span<const haylen::physics3d::Body3D> PhysicsWorld3DBinding::readBodies(lua_State* L, int index) {
    return BodyList3D::read(L, index, 1, "This list of bodies belongs to another 3D physics world.");
}

// Makes a list of bodies of the world with `newBodyList([bodies])`, filled from an array of its bodies.
int PhysicsWorld3DBinding::newBodyList(lua_State* L) {
    static_cast<void>(check(L));
    BodyList3D::push(L, 1, 2);
    return 1;
}

std::span<float> PhysicsWorld3DBinding::readTransformValues(lua_State* L, int index) {
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, index).getValues();
    const lua_Integer first = luaL_optinteger(L, index + 1, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, index + 1, "the first position is outside the buffer");
    return values.subspan(static_cast<std::size_t>(first - 1));
}

bool PhysicsWorld3DBinding::readInterpolated(lua_State* L, int index) {
    bool interpolated = false;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kReadFields})) {
        fields->read("interpolated", interpolated);
    }

    return interpolated;
}

// Copies the position and rotation of every body of a list of the world, seven floats each, into a float buffer with `readTransforms(bodies, buffer[, first[, {interpolated = false}]])`, blended between the last two steps by the interpolation of the frame clock when `interpolated` is `true`.
int PhysicsWorld3DBinding::readTransforms(lua_State* L) {
    const PhysicsWorld3D& world = check(L);
    const std::span<const haylen::physics3d::Body3D> bodies = readBodies(L, 2);
    std::optional<float> blend;
    if (readInterpolated(L, 5)) {
        blend = static_cast<float>(lua::Runtime::getEngine(L).getClock().getInterpolation());
    }

    world.readTransforms(bodies, readTransformValues(L, 3), blend);
    return 0;
}

// Moves every body of a list of the world to the position and rotation that a float buffer holds with `writeTransforms(bodies, buffer[, first])`.
int PhysicsWorld3DBinding::writeTransforms(lua_State* L) {
    PhysicsWorld3D& world = check(L);
    const std::span<const haylen::physics3d::Body3D> bodies = readBodies(L, 2);
    world.writeTransforms(bodies, readTransformValues(L, 3));
    return 0;
}

int PhysicsWorld3DBinding::isInterpolating(lua_State* L) {
    lua::Stack::push(L, check(L).isInterpolating());
    return 1;
}

int PhysicsWorld3DBinding::hasEnhancedInternalEdgeRemoval(lua_State* L) {
    lua::Stack::push(L, check(L).hasEnhancedInternalEdgeRemoval());
    return 1;
}

int PhysicsWorld3DBinding::setEnhancedInternalEdgeRemoval(lua_State* L) {
    check(L).setEnhancedInternalEdgeRemoval(lua::Stack::read<bool>(L, 3));
    return 0;
}

// Ends the world at once with everything it holds, before the collector frees the object.
int PhysicsWorld3DBinding::destroy(lua_State* L) {
    PhysicsWorld3D& world = lua::Userdata::check<PhysicsWorld3D>(L, 1);
    const bool ending = !world.isDestroyed();
    destroying = &world;
    world.destroy();
    destroying = nullptr;

    if (ending) {
        endObjects(L, 1);
    }

    return 0;
}

void PhysicsWorld3DBinding::follow(lua_State* L, int index) {
    const int object = lua_absindex(L, index);
    const std::shared_ptr<PhysicsWorld3D>& world = lua::Userdata::checkShared<PhysicsWorld3D>(L, object);

    lua_getiuservalue(L, object, 1);
    const ScriptedWorldLink3D& link = lua::Userdata::emplace<ScriptedWorldLink3D>(L);
    lua_setfield(L, -2, "link");
    lua_pop(L, 1);

    lua::Owners::pushWeakTable(L, kWorlds, "v");
    lua_pushvalue(L, object);
    lua_rawsetp(L, -2, world.get());
    lua_pop(L, 1);

    // clang-format off
    world->addDestroyHook([lifetime = link.lifetime.getLifetime(), jobs = &lua::Runtime::getEngine(L).getJobs(), main = lua::Runtime::getMainThread(L), raw = world.get(), weak = std::weak_ptr<PhysicsWorld3D>(world)] {
        if (destroying != raw && !lifetime.isEnded()) {
            postDestroyed(lifetime, *jobs, main, weak);
        }
    });
    // clang-format on
}

void PhysicsWorld3DBinding::postDestroyed(haylen::core::Lifetime lifetime, haylen::core::JobSystem& jobs, lua_State* main, const std::weak_ptr<PhysicsWorld3D>& world) {
    jobs.postToFrame([main, world] { announceDestroyed(main, world); }, std::move(lifetime));
}

// A world that the Lua object no longer holds has no listeners left, and the one that does finds its object in the table of the worlds of the state.
void PhysicsWorld3DBinding::announceDestroyed(lua_State* main, const std::weak_ptr<PhysicsWorld3D>& world) {
    const std::shared_ptr<PhysicsWorld3D> held = world.lock();
    if (!held) {
        return;
    }

    // clang-format off
    lua::Runtime::runReporting(main, [main, &held] {
        lua_pushcfunction(main, &lua::Binding::native<&callDestroyed>);
        lua_pushlightuserdata(main, held.get());
        lua::Runtime::protectedCall(main, 1, 0);
    });
    // clang-format on
}

int PhysicsWorld3DBinding::callDestroyed(lua_State* L) {
    const void* world = lua_touserdata(L, 1);
    lua::Owners::pushWeakTable(L, kWorlds, "v");
    if (lua_rawgetp(L, -1, world) == LUA_TUSERDATA) {
        endObjects(L, lua_gettop(L));
    }

    return 0;
}

void PhysicsWorld3DBinding::endObjects(lua_State* L, int worldIndex) {
    const int object = lua_absindex(L, worldIndex);
    lua::KeptObjects::take(L, object);
    Senses3DBinding::end(L, object);
    lua_pop(L, 1);
    dispatchDestroyed(L, object);
}

void PhysicsWorld3DBinding::dispatchDestroyed(lua_State* L, int worldIndex) {
    const int object = lua_absindex(L, worldIndex);
    lua::ObjectEvents& events = getEvents(L, object);
    if (!events.isHeard(Event::Destroyed)) {
        return;
    }

    lua_pushvalue(L, object);
    events.dispatch(L, Event::Destroyed, 1);
}

int PhysicsWorld3DBinding::isDestroyed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<PhysicsWorld3D>(L, 1).isDestroyed());
    return 1;
}

// Returns `{bodies, softBodies, activeBodies, stepThreads, stepMilliseconds, temporaryMemory, temporaryMemoryPeak}`.
int PhysicsWorld3DBinding::stats(lua_State* L) {
    const haylen::physics3d::WorldStats3D stats = check(L).getStats();
    lua_createtable(L, 0, 7);
    lua::Stack::push(L, stats.bodies);
    lua_setfield(L, -2, "bodies");
    lua::Stack::push(L, stats.softBodies);
    lua_setfield(L, -2, "softBodies");
    lua::Stack::push(L, stats.activeBodies);
    lua_setfield(L, -2, "activeBodies");
    lua::Stack::push(L, stats.stepThreads);
    lua_setfield(L, -2, "stepThreads");
    lua::Stack::push(L, stats.stepMilliseconds);
    lua_setfield(L, -2, "stepMilliseconds");
    lua_pushinteger(L, static_cast<lua_Integer>(stats.temporaryMemory));
    lua_setfield(L, -2, "temporaryMemory");
    lua_pushinteger(L, static_cast<lua_Integer>(stats.temporaryMemoryPeak));
    lua_setfield(L, -2, "temporaryMemoryPeak");
    return 1;
}

// Returns the hash of the whole state of the world with `stateHash()`, as an integer.
int PhysicsWorld3DBinding::stateHash(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).computeStateHash()));
    return 1;
}

// Saves the state of the world with `save([state])` into a new `WorldState3D`, or into the one it is given, which it returns, so a rollback that saves every step reuses its states.
int PhysicsWorld3DBinding::save(lua_State* L) {
    const PhysicsWorld3D& world = check(L);
    if (lua_isnoneornil(L, 2)) {
        world.save(lua::Userdata::emplace<haylen::physics3d::WorldState3D>(L));
        return 1;
    }

    world.save(lua::Userdata::check<haylen::physics3d::WorldState3D>(L, 2));
    lua_pushvalue(L, 2);
    return 1;
}

int PhysicsWorld3DBinding::restore(lua_State* L) {
    check(L).restore(lua::Userdata::check<haylen::physics3d::WorldState3D>(L, 2));
    return 0;
}

// Returns the portable state of the world as a string of bytes, which a script writes to a file or sends over the network.
int PhysicsWorld3DBinding::encode(lua_State* L) {
    std::vector<std::byte> bytes;
    check(L).encode(bytes);
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

// Takes the bytes of a portable state from a string or a data view.
int PhysicsWorld3DBinding::decode(lua_State* L) {
    PhysicsWorld3D& world = check(L);
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 2);
    world.decode(std::as_bytes(std::span(bytes.data(), bytes.size())));
    return 0;
}

int PhysicsWorld3DBinding::getBackend(lua_State* L) {
    lua::Stack::push(L, check(L).getBackendName());
    return 1;
}

int PhysicsWorld3DBinding::getCapabilities(lua_State* L) {
    Physics3DBinding::pushCapabilities(L, check(L).getCapabilities());
    return 1;
}

int PhysicsWorld3DBinding::getBodyCount(lua_State* L) {
    lua::Stack::push(L, check(L).getStats().bodies);
    return 1;
}

int PhysicsWorld3DBinding::getActiveBodyCount(lua_State* L) {
    lua::Stack::push(L, check(L).getStats().activeBodies);
    return 1;
}

void PhysicsWorld3DBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::ScriptedStepHooks<PhysicsWorld3D::StepPhase>>(L).install();
    lua::ClassBuilder<ScriptedWorldLink3D>(L).install();
    lua::ClassBuilder<haylen::physics3d::WorldState3D>(L).install();
    lua::ClassBuilder<PhysicsWorld3D>(L).function("step", &lua::Binding::native<&step>).function("newBodyList", &lua::Binding::native<&newBodyList>).function("addStepHook", &lua::Binding::native<&addStepHook>).function("addBody", &lua::Binding::native<&addBody>).function("addJoint", &lua::Binding::native<&addJoint>).function("addRaycast", &lua::Binding::native<&Cast3DBinding::addRaycast>).function("addShapeCast", &lua::Binding::native<&Cast3DBinding::addShapeCast>).function("addForceField", &lua::Binding::native<&ForceField3DBinding::addForceField>).function("explode", &lua::Binding::native<&ForceField3DBinding::explode>).function("addGrabber", &lua::Binding::native<&Grabber3DBinding::addGrabber>).function("addSoundOcclusion", &lua::Binding::native<&SoundOcclusion3DBinding::addSoundOcclusion>).function("addFracture", &lua::Binding::native<&Fracture3DBinding::addFracture>).function("addCharacter", &lua::Binding::native<&Character3DBinding::addCharacter>).function("addRigidCharacter", &lua::Binding::native<&RigidCharacter3DBinding::addRigidCharacter>).function("addWheeledVehicle", &lua::Binding::native<&WheeledVehicle3DBinding::addWheeledVehicle>).function("addTrackedVehicle", &lua::Binding::native<&TrackedVehicle3DBinding::addTrackedVehicle>).function("addBoat", &lua::Binding::native<&Boat3DBinding::addBoat>).function("addGltf", &lua::Binding::native<&GltfPhysics3DBinding::addGltf>).function("addSoftBody", &lua::Binding::native<&SoftBody3DBinding::addSoftBody>).function("querySoftBodies", &lua::Binding::native<&SoftBody3DBinding::querySoftBodies>).function("addRagdoll", &lua::Binding::native<&Ragdoll3DBinding::addRagdoll>).function("addChain", &lua::Binding::native<&Chain3DBinding::addChain>).function("addArticulation", &lua::Binding::native<&Articulation3DBinding::addArticulation>).function("reportNoise", &lua::Binding::native<&Senses3DBinding::reportNoise>).function("on", &lua::Binding::native<&on>).function("raycast", &lua::Binding::native<&PhysicsWorldQuery3DBinding::raycast>).function("raycastAny", &lua::Binding::native<&PhysicsWorldQuery3DBinding::raycastAny>).function("raycastAll", &lua::Binding::native<&PhysicsWorldQuery3DBinding::raycastAll>).function("castShape", &lua::Binding::native<&PhysicsWorldQuery3DBinding::castShape>).function("castShapeAny", &lua::Binding::native<&PhysicsWorldQuery3DBinding::castShapeAny>).function("castShapeAll", &lua::Binding::native<&PhysicsWorldQuery3DBinding::castShapeAll>).function("collideShape", &lua::Binding::native<&PhysicsWorldQuery3DBinding::collideShape>).function("overlapShape", &lua::Binding::native<&PhysicsWorldQuery3DBinding::overlapShape>).function("queryPoint", &lua::Binding::native<&PhysicsWorldQuery3DBinding::queryPoint>).function("querySphere", &lua::Binding::native<&PhysicsWorldQuery3DBinding::querySphere>).function("queryBox", &lua::Binding::native<&PhysicsWorldQuery3DBinding::queryBox>).function("raycastBatch", &lua::Binding::native<&PhysicsWorldQuery3DBinding::raycastBatch>).function("raycastBatchAsync", &lua::Binding::native<&PhysicsWorldQuery3DBinding::raycastBatchAsync>).function("readTransforms", &lua::Binding::native<&readTransforms>).function("writeTransforms", &lua::Binding::native<&writeTransforms>).property("interpolate", &lua::Binding::native<&isInterpolating>).property("enhancedInternalEdgeRemoval", &lua::Binding::native<&hasEnhancedInternalEdgeRemoval>, &lua::Binding::native<&setEnhancedInternalEdgeRemoval>).function("destroy", &lua::Binding::native<&destroy>).property("destroyed", &lua::Binding::native<&isDestroyed>).function("stats", &lua::Binding::native<&stats>).function("stateHash", &lua::Binding::native<&stateHash>).function("save", &lua::Binding::native<&save>).function("restore", &lua::Binding::native<&restore>).function("encode", &lua::Binding::native<&encode>).function("decode", &lua::Binding::native<&decode>).property("backend", &lua::Binding::native<&getBackend>).property("capabilities", &lua::Binding::native<&getCapabilities>).property("lastStep", &lua::Binding::native<&get<&PhysicsWorld3D::getLastStep>>).property("bodyCount", &lua::Binding::native<&getBodyCount>).property("activeBodyCount", &lua::Binding::native<&getActiveBodyCount>).property("gravity", &lua::Binding::native<&get<&PhysicsWorld3D::getGravity>>, &lua::Binding::native<&set<&PhysicsWorld3D::setGravity, haylen::math::Vec3>>).property("contactRules", &lua::Binding::native<&ContactRules3DBinding::getContactRules>, &lua::Binding::native<&ContactRules3DBinding::setContactRules>).property("collisionSteps", &lua::Binding::native<&get<&PhysicsWorld3D::getCollisionSteps>>, &lua::Binding::native<&set<&PhysicsWorld3D::setCollisionSteps, int>>).property("velocitySteps", &lua::Binding::native<&get<&PhysicsWorld3D::getVelocitySteps>>, &lua::Binding::native<&set<&PhysicsWorld3D::setVelocitySteps, int>>).property("positionSteps", &lua::Binding::native<&get<&PhysicsWorld3D::getPositionSteps>>, &lua::Binding::native<&set<&PhysicsWorld3D::setPositionSteps, int>>).property("sleepEnabled", &lua::Binding::native<&get<&PhysicsWorld3D::isSleepEnabled>>, &lua::Binding::native<&set<&PhysicsWorld3D::setSleepEnabled, bool>>).property("timeBeforeSleep", &lua::Binding::native<&get<&PhysicsWorld3D::getTimeBeforeSleep>>, &lua::Binding::native<&set<&PhysicsWorld3D::setTimeBeforeSleep, float>>).property("sleepVelocity", &lua::Binding::native<&get<&PhysicsWorld3D::getSleepVelocity>>, &lua::Binding::native<&set<&PhysicsWorld3D::setSleepVelocity, float>>).property("speculativeContactDistance", &lua::Binding::native<&get<&PhysicsWorld3D::getSpeculativeContactDistance>>, &lua::Binding::native<&set<&PhysicsWorld3D::setSpeculativeContactDistance, float>>).property("penetrationSlop", &lua::Binding::native<&get<&PhysicsWorld3D::getPenetrationSlop>>, &lua::Binding::native<&set<&PhysicsWorld3D::setPenetrationSlop, float>>).property("restitutionThreshold", &lua::Binding::native<&get<&PhysicsWorld3D::getRestitutionThreshold>>, &lua::Binding::native<&set<&PhysicsWorld3D::setRestitutionThreshold, float>>).property("hitThreshold", &lua::Binding::native<&get<&PhysicsWorld3D::getHitThreshold>>, &lua::Binding::native<&set<&PhysicsWorld3D::setHitThreshold, float>>).property("maxBodies", &lua::Binding::native<&getLimit<&WorldSettings3D::maxBodies>>).property("maxBodyPairs", &lua::Binding::native<&getLimit<&WorldSettings3D::maxBodyPairs>>).property("maxContactConstraints", &lua::Binding::native<&getLimit<&WorldSettings3D::maxContactConstraints>>).property("threads", &lua::Binding::native<&getLimit<&WorldSettings3D::threads>>).install();
    lua::SnapshotSubjects::add<PhysicsWorld3D>(L);
}

} // namespace haylen::lua::physics3d
