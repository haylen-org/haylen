#include "modules/CoreModule.hpp"

#include "core/CoreBinding.hpp"

namespace haylen::lua::modules {

void CoreModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::CoreBinding::install(L);
}

} // namespace haylen::lua::modules
