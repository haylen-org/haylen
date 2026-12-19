#include "modules/AccessibilityModule.hpp"

#include "platform/AccessibilityBinding.hpp"

namespace haylen::lua::modules {

void AccessibilityModule::install(haylen::core::Engine&, lua_State* L) {
    lua::platform::AccessibilityBinding::install(L);
}

} // namespace haylen::lua::modules
