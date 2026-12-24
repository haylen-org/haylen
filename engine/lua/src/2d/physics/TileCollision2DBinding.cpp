#include "2d/physics/TileCollision2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "2d/physics/Owner2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/tiled/Tiled2DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/KeptObjects.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::physics2d {

void TileCollision2DBinding::OwnerLink::disconnect() {
    const std::shared_ptr<Scripted> locked = std::exchange(collision, {}).lock();
    if (!locked) {
        return;
    }

    locked->helper->destroy();
    const int base = lua_gettop(state);
    lua::Owners::pushWeakTable(state, kCollisions, "v");
    if (lua_rawgetp(state, -1, locked.get()) == LUA_TUSERDATA) {
        lua_getiuservalue(state, -1, 1);
        lua::KeptObjects::release(state, -1, -2);
    }

    lua_settop(state, base);
}

bool TileCollision2DBinding::OwnerLink::isConnected() const noexcept {
    const std::shared_ptr<Scripted> locked = collision.lock();
    return locked && locked->isValid();
}

int TileCollision2DBinding::addTileCollision(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    const std::shared_ptr<haylen::tiled::Map2D>& map = lua::Userdata::checkShared<haylen::tiled::Map2D>(L, 2);
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 3, {kOptionFields}));

    auto collision = std::make_shared<Scripted>(world, std::make_shared<haylen::physics2d::TileCollision2D>(*world, map));
    lua::Userdata::emplace<Scripted>(L, collision);
    Owner2DBinding<haylen::physics2d::TileCollision2D>::keep(L);
    if (owner != 0) {
        lua::Owners::pushWeakTable(L, kCollisions, "v");
        lua_pushvalue(L, -2);
        lua_rawsetp(L, -2, collision.get());
        lua_pop(L, 1);
        lua::Owners::add(L, owner, std::make_shared<OwnerLink>(L, collision));
    }

    lua::Owners::hold(L, owner);
    return 1;
}

haylen::physics2d::TileCollision2D& TileCollision2DBinding::check(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::TileCollision2D>::check(L, "tile collision");
}

int TileCollision2DBinding::bodies(lua_State* L) {
    const std::vector<haylen::physics2d::Body2D> handles = check(L).getBodies();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::pushList(L, -1, handles);
    return 1;
}

int TileCollision2DBinding::update(lua_State* L) {
    check(L).update();
    return 0;
}

void TileCollision2DBinding::install(lua_State* L) {
    lua::ClassBuilder<Scripted>(L).function("bodies", &lua::Binding::native<&bodies>).property("valid", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::TileCollision2D>::isValid>).function("update", &lua::Binding::native<&update>).function("destroy", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::TileCollision2D>::destroy>).install();
}

} // namespace haylen::lua::physics2d
