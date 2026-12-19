#include "modules/ImGuiModule.hpp"

#include "ui/ImGuiBinding.hpp"

namespace haylen::lua::modules {

void ImGuiModule::install(haylen::core::Engine&, lua_State* L) {
    lua::ui::ImGuiBinding::install(L);
}

} // namespace haylen::lua::modules
