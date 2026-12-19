#include "modules/DisplayModule.hpp"

#include "platform/DisplayBinding.hpp"

namespace haylen::lua::modules {

void DisplayModule::install(haylen::core::Engine&, lua_State* L) {
    lua::platform::DisplayBinding::install(L);
}

} // namespace haylen::lua::modules
