#include "modules/ViewportModule.hpp"

#include "viewport/ViewportBinding.hpp"

namespace haylen::lua::modules {

void ViewportModule::install(haylen::core::Engine&, lua_State* L) {
    lua::viewport::ViewportBinding::install(L);
}

} // namespace haylen::lua::modules
