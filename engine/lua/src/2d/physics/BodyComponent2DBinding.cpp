#include "2d/physics/BodyComponent2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>

#include "2d/nodes/Nodes2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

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
    lua_pushcfunction(L, &lua::Binding::native<&attachTree>);
    lua_setfield(L, -2, "attachTree");
    lua_pushcfunction(L, &lua::Binding::native<&detachTree>);
    lua_setfield(L, -2, "detachTree");
    lua_pushcfunction(L, &lua::Binding::native<&componentBody>);
    lua_setfield(L, -2, "body");
}

// Attaches a tree to a world with `attachTree(tree, world)`, and keeps the world object for the bodies of the tree.
int BodyComponent2DBinding::attachTree(lua_State* L) {
    const std::shared_ptr<haylen::nodes2d::NodeTree2D>& tree = lua::Userdata::checkShared<haylen::nodes2d::NodeTree2D>(L, 1);
    const std::shared_ptr<haylen::physics2d::World2D>& world = lua::Userdata::checkShared<haylen::physics2d::World2D>(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().attachTree(tree, world);
    lua_getfield(L, LUA_REGISTRYINDEX, kWorlds);
    lua_pushvalue(L, 2);
    lua_rawsetp(L, -2, world.get());
    lua_pop(L, 1);
    return 0;
}

int BodyComponent2DBinding::detachTree(lua_State* L) {
    const haylen::nodes2d::NodeTree2D& tree = lua::Userdata::check<haylen::nodes2d::NodeTree2D>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().detachTree(tree);
    return 0;
}

// Returns the body of a body component with `body(component)`, or nil while the body waits for a world or for its node to turn on, or while Lua holds no object of its world.
int BodyComponent2DBinding::componentBody(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::optional<haylen::physics2d::Body2D> built = lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().findBody(component);
    if (!built) {
        lua_pushnil(L);
        return 1;
    }

    lua_getfield(L, LUA_REGISTRYINDEX, kWorlds);
    if (lua_rawgetp(L, -1, built->getWorld()) == LUA_TNIL) {
        return 1;
    }

    Physics2DBinding::push(L, -1, *built);
    return 1;
}

} // namespace haylen::lua::physics2d
