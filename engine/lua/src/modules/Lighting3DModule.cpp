#include "modules/Lighting3DModule.hpp"

#include "3d/lighting/Environment3DBinding.hpp"

namespace haylen::lua::modules {

void Lighting3DModule::install(haylen::core::Engine&, lua_State* L) {
    lua::lighting3d::Environment3DBinding::install(L);
}

} // namespace haylen::lua::modules
