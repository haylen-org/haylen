#include "modules/TextModule.hpp"

#include "text/TextBinding.hpp"

namespace haylen::lua::modules {

void TextModule::install(haylen::core::Engine&, lua_State* L) {
    lua::text::TextBinding::install(L);
}

} // namespace haylen::lua::modules
