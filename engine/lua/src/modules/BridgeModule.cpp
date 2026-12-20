#include "modules/BridgeModule.hpp"

#include "platform/BridgeBinding.hpp"

namespace haylen::lua::modules {

void BridgeModule::install(haylen::core::Engine&, lua_State* L) {
    lua::platform::BridgeBinding::install(L);
}

} // namespace haylen::lua::modules
