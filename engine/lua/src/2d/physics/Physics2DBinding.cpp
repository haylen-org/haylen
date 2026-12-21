#include "2d/physics/Physics2DBinding.hpp"

#include <optional>
#include <string>

#include "2d/physics/AssemblyBinding.hpp"
#include "2d/physics/BodyBinding.hpp"
#include "2d/physics/BodyComponent2DBinding.hpp"
#include "2d/physics/Character2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/DestructionBinding.hpp"
#include "2d/physics/FluidBinding.hpp"
#include "2d/physics/ForceFieldBinding.hpp"
#include "2d/physics/GrabberBinding.hpp"
#include "2d/physics/JointBinding.hpp"
#include "2d/physics/Senses2DBinding.hpp"
#include "2d/physics/TileCollision2DBinding.hpp"
#include "2d/physics/VehicleBinding.hpp"
#include "2d/physics/WorldBinding.hpp"
#include "2d/physics/WorldRaycastBinding.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::physics2d {

void Physics2DBinding::pushContact(lua_State* L, const haylen::physics2d::ContactEvent2D& contact) {
    lua_createtable(L, 0, 6);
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

// Creates a world with `newWorld({gravity = {0, 980}, pixelsPerMeter = 64, subSteps = 4, threads, continuous, sleepEnabled, interpolate, backend, owner, ...})`, stepped on the job system of the engine, whose backend is the selected one unless `backend` names another. Its owner ends it, as `world:destroy()` does.
int Physics2DBinding::newWorld(lua_State* L) {
    haylen::physics2d::Physics2DPlugin& physics = lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>();
    haylen::physics2d::WorldSettings2D settings = physics.getDefaultSettings();
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kWorldFields});
    if (fields) {
        fields->read("gravity", settings.gravity);
        fields->read("pixelsPerMeter", settings.pixelsPerMeter);
        fields->read("subSteps", settings.subSteps);
        fields->read("threads", settings.threads);
        fields->read("continuous", settings.continuous);
        fields->read("sleepEnabled", settings.sleepEnabled);
        fields->read("interpolate", settings.interpolate);
        fields->read("contactHertz", settings.contactHertz);
        fields->read("contactDampingRatio", settings.contactDampingRatio);
        fields->read("contactPushSpeed", settings.contactPushSpeed);
        fields->read("maxSpeed", settings.maxSpeed);
        fields->read("restitutionThreshold", settings.restitutionThreshold);
        fields->read("hitThreshold", settings.hitThreshold);
    }

    haylen::physics2d::Backend2D& backend = readBackend(L, 1);
    const int owner = lua::Owners::pushOwner(L, fields);
    const std::shared_ptr<haylen::physics2d::World2D> world = physics.createWorld(settings, backend);
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<haylen::physics2d::Physics2DPlugin::OwnedWorld>(world));
        lua_remove(L, owner);
    }

    lua::Userdata::emplace<haylen::physics2d::World2D>(L, world);
    WorldBinding::resetState(L, -1);
    return 1;
}

haylen::physics2d::Backend2D& Physics2DBinding::readBackend(lua_State* L, int options) {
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
    const luaL_Reg functions[] = {
        {"newWorld", &lua::Binding::native<&newWorld>}, {"backends", &lua::Binding::native<&getBackends>}, {"category", &lua::Binding::native<&getCategory>}, {"categories", &lua::Binding::native<&getCategories>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    AssemblyBinding::addFunctions(L);
    VehicleBinding::addFunctions(L);
    GrabberBinding::addFunctions(L);
    ForceFieldBinding::addFunctions(L);
    DestructionBinding::addFunctions(L);
    FluidBinding::addFunctions(L);
    WorldRaycastBinding::addFunctions(L);
    Senses2DBinding::addFunctions(L);
    CollisionShape2DBinding::addFunctions(L);
    BodyComponent2DBinding::addFunctions(L);
    return 1;
}

void Physics2DBinding::install(lua_State* L) {
    WorldBinding::install(L);
    BodyBinding::install(L);
    CollisionShape2DBinding::install(L);
    JointBinding::install(L);
    AssemblyBinding::install(L);
    VehicleBinding::install(L);
    Character2DBinding::install(L);
    GrabberBinding::install(L);
    ForceFieldBinding::install(L);
    DestructionBinding::install(L);
    FluidBinding::install(L);
    WorldRaycastBinding::install(L);
    Senses2DBinding::install(L);
    TileCollision2DBinding::install(L);
    BodyComponent2DBinding::install(L);
    lua::Binding::preload(L, "haylen.physics2d", &open);
}

} // namespace haylen::lua::physics2d
