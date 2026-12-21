#include "modules/XrModule.hpp"

#include "xr/XrBinding.hpp"

namespace haylen::lua::modules {

void XrModule::install(haylen::core::Engine&, lua_State* L) {
    lua::xr::XrBinding::install(L);
}

} // namespace haylen::lua::modules
