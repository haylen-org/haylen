#include "modules/SystemModule.hpp"

#include "platform/SystemBinding.hpp"

namespace haylen::lua::modules {

void SystemModule::install(haylen::core::Engine&, lua_State* L) {
    lua::platform::SystemBinding::install(L);
}

} // namespace haylen::lua::modules
