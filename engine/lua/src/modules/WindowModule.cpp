#include "modules/WindowModule.hpp"

#include "platform/WindowBinding.hpp"

namespace haylen::lua::modules {

void WindowModule::install(haylen::core::Engine&, lua_State* L) {
    lua::platform::WindowBinding::install(L);
}

} // namespace haylen::lua::modules
