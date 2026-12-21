#include "2d/physics/BodyList2DBinding.hpp"

#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/ScriptedHandle.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics2d {

haylen::physics2d::Body2D BodyList2DBinding::checkBody(lua_State* L, int world, int value) {
    const ScriptedHandle<haylen::physics2d::Body2D>& body = lua::Userdata::check<ScriptedHandle<haylen::physics2d::Body2D>>(L, value);
    if (!body.handle.isValid()) {
        luaL_error(L, "The 2D physics body was destroyed.");
    }
    if (body.handle.getWorld() != &lua::Userdata::check<haylen::physics2d::World2D>(L, world)) {
        luaL_error(L, "This 2D body belongs to another 2D physics world.");
    }

    return body.handle;
}

} // namespace haylen::lua::physics2d
