#include "2d/physics/BodyComponent2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>

#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::physics2d {

void BodyComponent2DBinding::install(lua_State* L) {
    lua_newtable(L);
    lua_createtable(L, 0, 1);
    lua_pushliteral(L, "v");
    lua_setfield(L, -2, "__mode");
    lua_setmetatable(L, -2);
    lua_setfield(L, LUA_REGISTRYINDEX, kWorlds);
}

void BodyComponent2DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&componentBody>);
    lua_setfield(L, -2, "body");
    lua_pushcfunction(L, &lua::Binding::native<&bodyNode>);
    lua_setfield(L, -2, "node");
}

void BodyComponent2DBinding::addWorld(lua_State* L, int index) {
    const int object = lua_absindex(L, index);
    const std::shared_ptr<haylen::physics2d::World2D>& world = lua::Userdata::checkShared<haylen::physics2d::World2D>(L, object);
    lua_getfield(L, LUA_REGISTRYINDEX, kWorlds);
    lua_pushvalue(L, object);
    lua_rawsetp(L, -2, world.get());
    lua_pop(L, 1);
}

// Returns the body of a body component with `body(component)`, or nil while the body waits for a physics world or for its node to turn on, or while Lua holds no object of its physics world.
int BodyComponent2DBinding::componentBody(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::optional<haylen::physics2d::Body2D> built = lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().findBody(component);
    if (!built) {
        lua_pushnil(L);
        return 1;
    }

    pushBody(L, *built);
    return 1;
}

// Returns the node whose component built a body with `node(body)`, or nil for a body that the app added itself and for one that is gone.
int BodyComponent2DBinding::bodyNode(lua_State* L) {
    const haylen::physics2d::Body2D& body = lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, 1).handle;
    lua::nodes::NodeBinding::pushNode(L, lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().findNode(body));
    return 1;
}

void BodyComponent2DBinding::pushBody(lua_State* L, const haylen::physics2d::Body2D& body) {
    if (!body.isValid()) {
        lua_pushnil(L);
        return;
    }

    lua_getfield(L, LUA_REGISTRYINDEX, kWorlds);
    if (lua_rawgetp(L, -1, body.getWorld()) != LUA_TNIL) {
        Physics2DBinding::push(L, -1, body);
        lua_replace(L, -2);
    }

    lua_replace(L, -2);
}

} // namespace haylen::lua::physics2d
