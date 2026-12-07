#include "text/TextBinding.hpp"

#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "text/BufferBinding.hpp"
#include "text/DocumentBinding.hpp"
#include "text/HighlighterBinding.hpp"
#include "text/LayoutBinding.hpp"
#include "text/LineHeightsBinding.hpp"
#include "text/RangeSetBinding.hpp"

namespace haylen::lua::text {

int TextBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"layout", &lua::Binding::native<&LayoutBinding::layout>}, {"newDocument", &lua::Binding::native<&DocumentBinding::newDocument>}, {"newBuffer", &lua::Binding::native<&BufferBinding::newBuffer>}, {"newHighlighter", &lua::Binding::native<&HighlighterBinding::newHighlighter>}, {"newRangeSet", &lua::Binding::native<&RangeSetBinding::newRangeSet>}, {"newLineHeights", &lua::Binding::native<&LineHeightsBinding::newLineHeights>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void TextBinding::install(lua_State* L) {
    LayoutBinding::install(L);
    DocumentBinding::install(L);
    BufferBinding::install(L);
    HighlighterBinding::install(L);
    RangeSetBinding::install(L);
    LineHeightsBinding::install(L);
    lua::Binding::preload(L, "haylen.text", &open);
}

} // namespace haylen::lua::text
