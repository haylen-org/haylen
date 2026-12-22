#include "haylen/lua/modules/Terrain3DModule.hpp"

#include "3d/terrain/Terrain3DBinding.hpp"

namespace haylen::lua::modules {

void Terrain3DModule::install(haylen::core::Engine&, lua_State* L) {
    lua::terrain3d::Terrain3DBinding::install(L);
}

} // namespace haylen::lua::modules
