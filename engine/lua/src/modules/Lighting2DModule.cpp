#include "modules/Lighting2DModule.hpp"

#include "2d/lighting/Lighting2DBinding.hpp"

namespace haylen::lua::modules {

void Lighting2DModule::install(haylen::core::Engine&, lua_State* L) {
    lua::lighting2d::Lighting2DBinding::install(L);
}

} // namespace haylen::lua::modules
