#include "modules/PreferencesModule.hpp"

#include "storage/PreferencesBinding.hpp"

namespace haylen::lua::modules {

void PreferencesModule::install(haylen::core::Engine&, lua_State* L) {
    lua::storage::PreferencesBinding::install(L);
}

} // namespace haylen::lua::modules
