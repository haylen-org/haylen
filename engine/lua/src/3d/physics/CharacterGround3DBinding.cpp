#include "3d/physics/CharacterGround3DBinding.hpp"

#include "3d/physics/Physics3DBinding.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::physics3d {

void CharacterGround3DBinding::push(lua_State* L, int worldIndex, const haylen::physics3d::CharacterGround3D& ground) {
    const int world = lua_absindex(L, worldIndex);
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, ground.state);
    lua_setfield(L, -2, "state");
    lua::Stack::push(L, ground.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, ground.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, ground.velocity);
    lua_setfield(L, -2, "velocity");
    if (ground.body) {
        Physics3DBinding::pushBody(L, world, *ground.body);
        lua_setfield(L, -2, "body");
    }
}

} // namespace haylen::lua::physics3d
