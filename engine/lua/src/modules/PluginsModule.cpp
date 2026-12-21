#include "modules/PluginsModule.hpp"

#include "core/PluginsBinding.hpp"

namespace haylen::lua::modules {

void PluginsModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::PluginsBinding::install(L);
}

} // namespace haylen::lua::modules
