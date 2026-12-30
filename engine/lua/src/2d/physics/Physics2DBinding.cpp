#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/BodyList2DBinding.hpp"

#include <array>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/physics/Assembly2DBinding.hpp"
#include "2d/physics/Body2DBinding.hpp"
#include "2d/physics/BodyComponent2DBinding.hpp"
#include "2d/physics/BodyEvents2DBinding.hpp"
#include "2d/physics/Character2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Destruction2DBinding.hpp"
#include "2d/physics/Fluid2DBinding.hpp"
#include "2d/physics/ForceField2DBinding.hpp"
#include "2d/physics/Grabber2DBinding.hpp"
#include "2d/physics/Joint2DBinding.hpp"
#include "2d/physics/PhysicsWorld2DBinding.hpp"
#include "2d/physics/PhysicsWorldQuery2DBinding.hpp"
#include "2d/physics/RigidCharacter2DBinding.hpp"
#include "2d/physics/Senses2DBinding.hpp"
#include "2d/physics/SoundOcclusion2DBinding.hpp"
#include "2d/physics/TileCollision2DBinding.hpp"
#include "2d/physics/Vehicle2DBinding.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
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

namespace haylen::lua::physics2d {

void Physics2DBinding::pushContact(lua_State* L, const haylen::physics2d::ContactEvent2D& contact) {
    lua_createtable(L, 0, 8);
    if (contact.pointCount > 0) {
        lua::Stack::push(L, contact.points[0].point);
        lua_setfield(L, -2, "point");
    }

    lua::Stack::push(L, contact.normal);
    lua_setfield(L, -2, "normal");
    setNumber(L, "speed", contact.speed);
    lua_createtable(L, static_cast<int>(contact.pointCount), 0);
    for (std::size_t index = 0; index < contact.pointCount; ++index) {
        const haylen::physics2d::ContactPoint2D& point = contact.points[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, point.point);
        lua_setfield(L, -2, "point");
        setNumber(L, "separation", point.separation);
        setNumber(L, "normalImpulse", point.normalImpulse);
        setNumber(L, "tangentImpulse", point.tangentImpulse);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "points");
    pushChild(L, contact.firstShape);
    lua_setfield(L, -2, "firstShape");
    pushChild(L, contact.secondShape);
    lua_setfield(L, -2, "secondShape");
}

void Physics2DBinding::setContactNumbers(lua_State* L, const haylen::physics2d::ContactEvent2D& contact) {
    const haylen::math::Vec2 point = contact.pointCount > 0 ? contact.points[0].point : haylen::math::Vec2{};
    setNumber(L, "x", point.x);
    setNumber(L, "y", point.y);
    setNumber(L, "normalX", contact.normal.x);
    setNumber(L, "normalY", contact.normal.y);
    setNumber(L, "speed", contact.speed);
}

void Physics2DBinding::pushChild(lua_State* L, std::optional<std::uint32_t> child) {
    if (!child) {
        lua_pushnil(L);
        return;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(*child) + 1);
}

void Physics2DBinding::setNumber(lua_State* L, const char* name, float value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, name);
}

// Returns the 2D physics world of a world with `world(world, {gravity = {0, 980}, pixelsPerMeter = 64, subSteps = 4, threads, continuous, sleepEnabled, interpolate, backend, ...})`, which the world makes the first time it is asked for, and again once it was removed, with the settings of `haylen.json` and the options, stepped on the job system of the engine, whose backend is the selected one unless `backend` names another. It ends with the world, and options for a world that already has a physics world raise an error.
int Physics2DBinding::world(lua_State* L) {
    haylen::nodes::World& nodesWorld = lua::nodes::WorldBinding::check(L, 1);
    haylen::physics2d::Physics2DPlugin& physics = lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>();
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kWorldFields});
    std::shared_ptr<haylen::physics2d::PhysicsWorld2D> held = physics.findWorld(nodesWorld);
    if (held && fields) {
        throw std::logic_error("The world already has a 2D physics world. Destroy it with \"destroy\" before you give the world one with other options.");
    }

    if (held && lua::nodes::WorldBinding::pushPart(L, nodesWorld, haylen::physics2d::Physics2DPlugin::kWorldPart)) {
        if (lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, -1) == held) {
            return 1;
        }

        lua_pop(L, 1);
    }

    if (!held) {
        haylen::physics2d::WorldSettings2D settings = physics.getDefaultSettings();
        if (fields) {
            fields->read("gravity", settings.gravity);
            fields->read("pixelsPerMeter", settings.pixelsPerMeter);
            fields->read("subSteps", settings.subSteps);
            fields->read("threads", settings.threads);
            fields->read("continuous", settings.continuous);
            fields->read("sleepEnabled", settings.sleepEnabled);
            fields->read("interpolate", settings.interpolate);
            if (fields->push("contactSpring")) {
                settings.contactSpring = Joint2DBinding::readSpring(L, -1, settings.contactSpring);
                lua_pop(L, 1);
            }

            fields->read("contactPushSpeed", settings.contactPushSpeed);
            fields->read("maxLinearSpeed", settings.maxLinearSpeed);
            fields->read("restitutionThreshold", settings.restitutionThreshold);
            fields->read("hitThreshold", settings.hitThreshold);
        }

        held = physics.createWorld(nodesWorld, settings, readBackend(L, 2));
    }

    lua::Userdata::emplace<haylen::physics2d::PhysicsWorld2D>(L, held);
    PhysicsWorld2DBinding::resetState(L, -1);
    BodyComponent2DBinding::addWorld(L, -1);
    lua::nodes::WorldBinding::keepPart(L, nodesWorld, haylen::physics2d::Physics2DPlugin::kWorldPart, -1);
    return 1;
}

std::shared_ptr<haylen::physics2d::Backend2D> Physics2DBinding::readBackend(lua_State* L, int options) {
    haylen::physics2d::BackendRegistry2D& backends = lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().getBackends();
    if (!lua_istable(L, options)) {
        return backends.getSelected();
    }

    if (lua_getfield(L, options, "backend") == LUA_TNIL) {
        lua_pop(L, 1);
        return backends.getSelected();
    }

    lua::Table::requireType(L, "backend", LUA_TSTRING);
    const std::string name = lua_tostring(L, -1);
    lua_pop(L, 1);
    return backends.get(name);
}

// Returns the names of the registered backends with `backends()`, in the order of their names.
int Physics2DBinding::getBackends(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().getBackends().getNames());
    return 1;
}

// Returns what a backend offers besides the bodies with `capabilities([backend])`, of the selected backend without a name.
int Physics2DBinding::getCapabilities(lua_State* L) {
    const haylen::physics2d::BackendRegistry2D& backends = lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().getBackends();
    const std::shared_ptr<haylen::physics2d::Backend2D> backend = lua_isnoneornil(L, 1) ? backends.getSelected() : backends.get(luaL_checkstring(L, 1));
    pushCapabilities(L, backend->getCapabilities());
    return 1;
}

void Physics2DBinding::pushCapabilities(lua_State* L, const haylen::physics2d::PhysicsCapabilities2D& capabilities) {
    const std::array<std::pair<const char*, bool>, 13> fields{{{"joints", capabilities.joints}, {"rayQueries", capabilities.rayQueries}, {"shapeQueries", capabilities.shapeQueries}, {"contacts", capabilities.contacts}, {"contactFilter", capabilities.contactFilter}, {"shapeParts", capabilities.shapeParts}, {"characters", capabilities.characters}, {"snapshots", capabilities.snapshots}, {"oneWayPlatforms", capabilities.oneWayPlatforms}, {"motionLocks", capabilities.motionLocks}, {"massSettings", capabilities.massSettings}, {"mutableCompounds", capabilities.mutableCompounds}, {"debugDrawing", capabilities.debugDrawing}}};
    lua_createtable(L, 0, static_cast<int>(fields.size()));
    for (const auto& [name, named] : fields) {
        lua_pushboolean(L, named ? 1 : 0);
        lua_setfield(L, -2, name);
    }
}

// Returns the bit of a category of `physics2d.categories` in `haylen.json` with `category(name)`.
int Physics2DBinding::getCategory(lua_State* L) {
    const std::uint32_t bit = lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().getCategories().getBit(luaL_checkstring(L, 1));
    lua_pushinteger(L, static_cast<lua_Integer>(bit));
    return 1;
}

// Returns the names of the categories with `categories()`, in the order of their bits.
int Physics2DBinding::getCategories(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().getCategories().getNames());
    return 1;
}

int Physics2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"world", &lua::Binding::native<&world>},
        {"backends", &lua::Binding::native<&getBackends>},
        {"capabilities", &lua::Binding::native<&getCapabilities>},
        {"category", &lua::Binding::native<&getCategory>},
        {"categories", &lua::Binding::native<&getCategories>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    Destruction2DBinding::addFunctions(L);
    PhysicsWorldQuery2DBinding::addFunctions(L);
    CollisionShape2DBinding::addFunctions(L);
    BodyComponent2DBinding::addFunctions(L);
    BodyEvents2DBinding::addFunctions(L);
    return 1;
}

void Physics2DBinding::install(lua_State* L) {
    PhysicsWorld2DBinding::install(L);
    BodyList2D::install(L);
    Body2DBinding::install(L);
    CollisionShape2DBinding::install(L);
    Joint2DBinding::install(L);
    Assembly2DBinding::install(L);
    Vehicle2DBinding::install(L);
    Character2DBinding::install(L);
    RigidCharacter2DBinding::install(L);
    Grabber2DBinding::install(L);
    ForceField2DBinding::install(L);
    Destruction2DBinding::install(L);
    Fluid2DBinding::install(L);
    PhysicsWorldQuery2DBinding::install(L);
    Senses2DBinding::install(L);
    SoundOcclusion2DBinding::install(L);
    TileCollision2DBinding::install(L);
    BodyComponent2DBinding::install(L);
    BodyEvents2DBinding::install(L);
    lua::Binding::preload(L, "haylen.physics2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::physics2d
