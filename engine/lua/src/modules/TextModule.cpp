#include "modules/TextModule.hpp"

#include <lua.hpp>

#include <array>

#include "2d/graphics/Graphics2DBinding.hpp"
#include "2d/graphics/RichText2DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "text/TextBinding.hpp"

namespace haylen::lua::modules {

// The functions that measure text take the options of the draws of 2D, so a script measures and draws with one table.
int TextModule::open(lua_State* L) {
    lua::text::TextBinding::pushFunctions(L);
    const auto functions = std::to_array<luaL_Reg>({
        {"measure", &lua::Binding::native<&lua::graphics2d::Graphics2DBinding::measureText>},
        {"measureRichText", &lua::Binding::native<&lua::graphics2d::RichText2DBinding::measureRichText>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
    return 1;
}

void TextModule::install(haylen::core::Engine&, lua_State* L) {
    lua::text::TextBinding::install(L);
    lua::Binding::preload(L, "haylen.text", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::modules
