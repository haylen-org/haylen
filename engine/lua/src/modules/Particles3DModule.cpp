#include "haylen/lua/modules/Particles3DModule.hpp"

#include "3d/particles/Emitter3DBinding.hpp"

namespace haylen::lua::modules {

void Particles3DModule::install(haylen::core::Engine&, lua_State* L) {
    lua::particles3d::Emitter3DBinding::install(L);
}

} // namespace haylen::lua::modules
