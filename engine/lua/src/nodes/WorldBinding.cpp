#include "nodes/WorldBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "nodes/NodeBinding.hpp"
#include "nodes/OwnedWorld.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::nodes {

using haylen::nodes::World;

void WorldBinding::install(lua_State* L) {
    lua_newtable(L);
    lua_setfield(L, LUA_REGISTRYINDEX, kParts);
    lua::ClassBuilder<World>(L).property("destroyed", &lua::Binding::native<&destroyed>).property("paused", &lua::Binding::native<&paused>).function("destroy", &lua::Binding::native<&destroy>).function("instantiate", &lua::Binding::native<&NodeBinding::worldInstantiate>).function("instantiateAsync", &lua::Binding::native<&NodeBinding::worldInstantiateAsync>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<World>>).install();
    lua::RegisteredObjects::add<World>(L);
}

void WorldBinding::push(lua_State* L, std::shared_ptr<World> world) {
    lua::Userdata::emplace<World>(L, std::move(world));
}

World& WorldBinding::check(lua_State* L, int index) {
    World& world = lua::Userdata::check<World>(L, index);
    if (world.isDestroyed()) {
        throw std::logic_error("The world is destroyed, so it holds no trees or parts anymore. Use the world of the scene that runs, or make a new one with \"nodes.newWorld\".");
    }

    return world;
}

bool WorldBinding::pushPart(lua_State* L, const World& world, std::string_view key) {
    lua_getfield(L, LUA_REGISTRYINDEX, kParts);
    if (lua_rawgetp(L, -1, &world) != LUA_TTABLE) {
        lua_pop(L, 2);
        return false;
    }

    lua::Stack::push(L, key);
    lua_rawget(L, -2);
    lua_replace(L, -3);
    lua_pop(L, 1);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return false;
    }

    return true;
}

// The first part of a world that Lua keeps makes the table of its parts, which the end of the world forgets while the Lua state runs.
void WorldBinding::keepPart(lua_State* L, World& world, std::string_view key, int index) {
    const int value = lua_absindex(L, index);
    lua_getfield(L, LUA_REGISTRYINDEX, kParts);
    if (lua_rawgetp(L, -1, &world) != LUA_TTABLE) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_rawsetp(L, -3, &world);

        const World* raw = &world;
        lua_State* main = lua::Runtime::getMainThread(L);
        const haylen::core::Lifetime running = lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getLifetime();
        // clang-format off
        world.getLifetime().onEnd([raw, main, running] {
            if (!running.isEnded()) {
                forgetParts(main, raw);
            }
        });
        // clang-format on
    }

    lua::Stack::push(L, key);
    lua_pushvalue(L, value);
    lua_rawset(L, -3);
    lua_pop(L, 2);
}

void WorldBinding::forgetParts(lua_State* L, const World* world) {
    lua_getfield(L, LUA_REGISTRYINDEX, kParts);
    lua_pushnil(L);
    lua_rawsetp(L, -2, world);
    lua_pop(L, 1);
}

int WorldBinding::create(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kWorldFields});
    const int owner = lua::Owners::pushOwner(L, fields);
    std::shared_ptr<World> world = lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().createWorld();
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<OwnedWorld>(world));
    }

    push(L, std::move(world));
    lua::Owners::hold(L, owner);
    return 1;
}

int WorldBinding::destroy(lua_State* L) {
    lua::Userdata::check<World>(L, 1).destroy();
    return 0;
}

int WorldBinding::destroyed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<World>(L, 1).isDestroyed());
    return 1;
}

int WorldBinding::paused(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<World>(L, 1).isPaused());
    return 1;
}

} // namespace haylen::lua::nodes
