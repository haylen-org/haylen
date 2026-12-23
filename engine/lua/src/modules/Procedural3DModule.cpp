#include "haylen/lua/modules/Procedural3DModule.hpp"

#include "3d/procedural/Procedural3DBinding.hpp"

namespace haylen::lua::modules {

void Procedural3DModule::install(haylen::core::Engine&, lua_State* L) {
    lua::procedural3d::Procedural3DBinding::install(L);
}

} // namespace haylen::lua::modules
