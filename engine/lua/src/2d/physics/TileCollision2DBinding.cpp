#include "2d/physics/TileCollision2DBinding.hpp"

#include <lua.hpp>

#include <utility>
#include <vector>

#include "2d/physics/Physics2DBinding.hpp"
#include "2d/tiled/TiledBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::physics2d {

void TileCollision2DBinding::OwnerLink::disconnect() {
    if (const std::shared_ptr<Scripted> locked = collision.lock()) {
        locked->object.remove();
    }

    collision.reset();
}

bool TileCollision2DBinding::OwnerLink::isConnected() const noexcept {
    const std::shared_ptr<Scripted> locked = collision.lock();
    return locked && locked->object.isValid();
}

int TileCollision2DBinding::addTileCollision(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    const std::shared_ptr<haylen::tiled::Map2D>& map = lua::Userdata::checkShared<haylen::tiled::Map2D>(L, 2);
    int owner = 0;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kOptionFields});
        if (lua_getfield(L, 3, "owner") != LUA_TNIL) {
            lua::Owners::checkOwner(L, -1);
            owner = lua_gettop(L);
        }
    }

    if (owner == 0) {
        owner = lua::Owners::pushDefault(L);
    }

    auto collision = std::make_shared<Scripted>(world, map);
    if (owner != 0) {
        lua::Owners::add(L, owner, std::make_shared<OwnerLink>(collision));
    }

    lua::Userdata::emplace<Scripted>(L, std::move(collision));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    return 1;
}

haylen::physics2d::TileCollision2D& TileCollision2DBinding::check(lua_State* L) {
    return lua::Userdata::check<Scripted>(L, 1).object;
}

int TileCollision2DBinding::bodies(lua_State* L) {
    const std::vector<haylen::physics2d::Body2D> handles = check(L).getBodies();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::pushList(L, -1, handles);
    return 1;
}

int TileCollision2DBinding::isValid(lua_State* L) {
    lua::Stack::push(L, check(L).isValid());
    return 1;
}

int TileCollision2DBinding::update(lua_State* L) {
    check(L).update();
    return 0;
}

int TileCollision2DBinding::remove(lua_State* L) {
    check(L).remove();
    return 0;
}

void TileCollision2DBinding::install(lua_State* L) {
    lua::ClassBuilder<Scripted>(L).function("bodies", &lua::Binding::native<&bodies>).property("valid", &isValid).function("update", &lua::Binding::native<&update>).function("remove", &lua::Binding::native<&remove>).install();
}

} // namespace haylen::lua::physics2d
