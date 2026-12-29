#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/Articulation3DBinding.hpp"
#include "3d/physics/Chain3DBinding.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/physics/Boat3DBinding.hpp"
#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/BodyEvents3DBinding.hpp"
#include "3d/physics/BodyList3DBinding.hpp"
#include "3d/physics/Cast3DBinding.hpp"
#include "3d/physics/Character3DBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/ForceField3DBinding.hpp"
#include "3d/physics/Fracture3DBinding.hpp"
#include "3d/physics/GltfPhysics3DBinding.hpp"
#include "3d/physics/Grabber3DBinding.hpp"
#include "3d/physics/Joint3DBinding.hpp"
#include "3d/physics/PhysicsWorld3DBinding.hpp"
#include "3d/physics/PhysicsWorldQuery3DBinding.hpp"
#include "3d/physics/Ragdoll3DBinding.hpp"
#include "3d/physics/RigidCharacter3DBinding.hpp"
#include "3d/physics/Senses3DBinding.hpp"
#include "3d/physics/SoftBody3DBinding.hpp"
#include "3d/physics/SoundOcclusion3DBinding.hpp"
#include "3d/physics/TrackedVehicle3DBinding.hpp"
#include "3d/physics/Vehicle3DBinding.hpp"
#include "3d/physics/WheeledVehicle3DBinding.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/World.hpp"
#include "nodes/WorldBinding.hpp"
#include "physics/BodyValues.hpp"

namespace haylen::lua::physics3d {

// Returns the 3D physics world of a world with `world(world, {gravity, collisionSteps, velocitySteps, positionSteps, sleepEnabled, timeBeforeSleep, sleepVelocity, speculativeContactDistance, penetrationSlop, restitutionThreshold, hitThreshold, maxBodies, maxBodyPairs, maxContactConstraints, threads, interpolate, enhancedInternalEdgeRemoval, backend})`, which the world makes the first time it is asked for, and again once it was destroyed, with the settings of the `physics3d` section of `haylen.json` and the options, and whose backend is the selected one unless `backend` names another. It ends with the world, and options for a world that already has a physics world raise an error.
int Physics3DBinding::world(lua_State* L) {
    haylen::nodes::World& nodesWorld = lua::nodes::WorldBinding::check(L, 1);
    haylen::physics3d::Physics3DPlugin& plugin = lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>();
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {haylen::physics3d::WorldSettings3D::kKeys, kBackendFields});
    std::shared_ptr<haylen::physics3d::PhysicsWorld3D> held = plugin.findWorld(nodesWorld);
    if (held && fields) {
        throw std::logic_error("The world already has a 3D physics world. Destroy it with \"destroy\" before you give the world one with other options.");
    }

    if (held && lua::nodes::WorldBinding::pushPart(L, nodesWorld, haylen::physics3d::Physics3DPlugin::kWorldPart)) {
        if (lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, -1) == held) {
            return 1;
        }

        lua_pop(L, 1);
    }

    if (!held) {
        haylen::physics3d::WorldSettings3D settings = plugin.getDefaultSettings();
        if (fields) {
            fields->read("gravity", settings.gravity);
            fields->read("collisionSteps", settings.collisionSteps);
            fields->read("velocitySteps", settings.velocitySteps);
            fields->read("positionSteps", settings.positionSteps);
            fields->read("sleepEnabled", settings.sleepEnabled);
            fields->read("timeBeforeSleep", settings.timeBeforeSleep);
            fields->read("sleepVelocity", settings.sleepVelocity);
            fields->read("speculativeContactDistance", settings.speculativeContactDistance);
            fields->read("penetrationSlop", settings.penetrationSlop);
            fields->read("restitutionThreshold", settings.restitutionThreshold);
            fields->read("hitThreshold", settings.hitThreshold);
            fields->read("maxBodies", settings.maxBodies);
            fields->read("maxBodyPairs", settings.maxBodyPairs);
            fields->read("maxContactConstraints", settings.maxContactConstraints);
            fields->read("threads", settings.threads);
            fields->read("interpolate", settings.interpolate);
            fields->read("enhancedInternalEdgeRemoval", settings.enhancedInternalEdgeRemoval);
        }

        held = plugin.createWorld(nodesWorld, settings, readBackend(L, 2));
    }

    lua::Userdata::emplace<haylen::physics3d::PhysicsWorld3D>(L, held);
    PhysicsWorld3DBinding::resetState(L, -1);
    PhysicsWorld3DBinding::follow(L, -1);
    Vehicle3DBinding::addWorld(L, -1);
    lua::nodes::WorldBinding::keepPart(L, nodesWorld, haylen::physics3d::Physics3DPlugin::kWorldPart, -1);
    return 1;
}

void Physics3DBinding::pushBody(lua_State* L, int worldIndex, const haylen::physics3d::Body3D& body) {
    const int owner = lua_absindex(L, worldIndex);
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, owner);
    const std::uint64_t serial = body.isValid() ? world->getBodySerial(body) : 0;
    if (serial != 0 && lua::physics::BodyValues::push(L, owner, serial)) {
        return;
    }

    lua::Userdata::emplace<ScriptedBody3D>(L, ScriptedBody3D{.world = world, .body = body});
    lua_pushvalue(L, owner);
    lua_setiuservalue(L, -2, 1);
    if (serial != 0) {
        lua::physics::BodyValues::keep(L, owner, serial);
    }
}

haylen::physics3d::Backend3D& Physics3DBinding::findBackend(lua_State* L, std::string_view name) {
    return lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().getBackends().get(name);
}

haylen::physics3d::Backend3D& Physics3DBinding::readBackend(lua_State* L, int options, haylen::physics3d::Backend3D& fallback) {
    if (!lua_istable(L, options)) {
        return fallback;
    }

    if (lua_getfield(L, options, "backend") == LUA_TNIL) {
        lua_pop(L, 1);
        return fallback;
    }

    lua::Table::requireType(L, "backend", LUA_TSTRING);
    const std::string name = lua_tostring(L, -1);
    lua_pop(L, 1);
    return findBackend(L, name);
}

haylen::physics3d::Backend3D& Physics3DBinding::readBackend(lua_State* L, int options) {
    return readBackend(L, options, lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().getBackends().getSelected());
}

// Returns the bit of a category of `physics3d.categories` in `haylen.json` with `category(name)`.
int Physics3DBinding::getCategory(lua_State* L) {
    const std::uint32_t bit = lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().getCategories().getBit(luaL_checkstring(L, 1));
    lua_pushinteger(L, static_cast<lua_Integer>(bit));
    return 1;
}

// Returns the names of the categories with `categories()`, in the order of their bits.
int Physics3DBinding::getCategories(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().getCategories().getNames());
    return 1;
}

// Returns the names of the registered backends with `backends()`, in the order of their names.
int Physics3DBinding::getBackends(lua_State* L) {
    const std::vector<std::string> names = lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().getBackends().getNames();
    lua::Stack::push(L, names);
    return 1;
}

// Returns what a backend offers besides the bodies with `capabilities([backend])`, of the selected backend without a name.
int Physics3DBinding::getCapabilities(lua_State* L) {
    const haylen::physics3d::BackendRegistry3D& backends = lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().getBackends();
    const haylen::physics3d::Backend3D& backend = lua_isnoneornil(L, 1) ? backends.getSelected() : backends.get(luaL_checkstring(L, 1));
    pushCapabilities(L, backend.getCapabilities());
    return 1;
}

void Physics3DBinding::pushCapabilities(lua_State* L, const haylen::physics3d::PhysicsCapabilities3D& capabilities) {
    const std::array<std::pair<const char*, bool>, 20> fields{{{"joints", capabilities.joints}, {"jointDrives", capabilities.jointDrives}, {"articulations", capabilities.articulations}, {"ignoredPairs", capabilities.ignoredPairs}, {"rayQueries", capabilities.rayQueries}, {"shapeQueries", capabilities.shapeQueries}, {"contactFilter", capabilities.contactFilter}, {"characters", capabilities.characters}, {"rigidCharacters", capabilities.rigidCharacters}, {"wheeledVehicles", capabilities.wheeledVehicles}, {"trackedVehicles", capabilities.trackedVehicles}, {"softBodies", capabilities.softBodies}, {"buoyancy", capabilities.buoyancy}, {"snapshots", capabilities.snapshots}, {"mutableCompounds", capabilities.mutableCompounds}, {"motionLocks", capabilities.motionLocks}, {"motionQuality", capabilities.motionQuality}, {"combineRules", capabilities.combineRules}, {"originShift", capabilities.originShift}, {"debugDrawing", capabilities.debugDrawing}}};
    lua_createtable(L, 0, static_cast<int>(fields.size()));
    for (const auto& [name, named] : fields) {
        lua_pushboolean(L, named ? 1 : 0);
        lua_setfield(L, -2, name);
    }
}

int Physics3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"world", &lua::Binding::native<&world>},
        {"backends", &lua::Binding::native<&getBackends>},
        {"capabilities", &lua::Binding::native<&getCapabilities>},
        {"category", &lua::Binding::native<&getCategory>},
        {"categories", &lua::Binding::native<&getCategories>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    CollisionShape3DBinding::addFunctions(L);
    Fracture3DBinding::addFunctions(L);
    SoftBody3DBinding::addFunctions(L);
    PhysicsWorldQuery3DBinding::addFunctions(L);
    Vehicle3DBinding::addFunctions(L);
    BodyEvents3DBinding::addFunctions(L);
    return 1;
}

void Physics3DBinding::install(lua_State* L) {
    PhysicsWorld3DBinding::install(L);
    BodyList3D::install(L);
    Body3DBinding::install(L);
    BodyEvents3DBinding::install(L);
    Joint3DBinding::install(L);
    CollisionShape3DBinding::install(L);
    PhysicsWorldQuery3DBinding::install(L);
    Cast3DBinding::install(L);
    ForceField3DBinding::install(L);
    Grabber3DBinding::install(L);
    SoundOcclusion3DBinding::install(L);
    Fracture3DBinding::install(L);
    Character3DBinding::install(L);
    RigidCharacter3DBinding::install(L);
    WheeledVehicle3DBinding::install(L);
    Vehicle3DBinding::install(L);
    Senses3DBinding::install(L);
    TrackedVehicle3DBinding::install(L);
    Boat3DBinding::install(L);
    GltfPhysics3DBinding::install(L);
    SoftBody3DBinding::install(L);
    Ragdoll3DBinding::install(L);
    Chain3DBinding::install(L);
    Articulation3DBinding::install(L);
    lua::Binding::preload(L, "haylen.physics3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::physics3d
