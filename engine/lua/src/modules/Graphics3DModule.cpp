#include "modules/Graphics3DModule.hpp"

#include "3d/graphics/Graphics3DBinding.hpp"

namespace haylen::lua::modules {

void Graphics3DModule::install(haylen::core::Engine&, lua_State* L) {
    lua::graphics3d::Graphics3DBinding::install(L);
}

} // namespace haylen::lua::modules
