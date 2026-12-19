#include "modules/PlatformModule.hpp"

#include "platform/PlatformBinding.hpp"

namespace haylen::lua::modules {

void PlatformModule::install(haylen::core::Engine&, lua_State* L) {
    lua::platform::PlatformBinding::install(L);
}

} // namespace haylen::lua::modules
