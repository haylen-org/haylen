#include "modules/GraphicsModule.hpp"

#include "graphics/GraphicsBinding.hpp"

namespace haylen::lua::modules {

void GraphicsModule::install(haylen::core::Engine&, lua_State* L) {
    lua::graphics::GraphicsBinding::install(L);
}

} // namespace haylen::lua::modules
