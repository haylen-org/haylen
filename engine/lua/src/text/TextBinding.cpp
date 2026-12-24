#include "text/TextBinding.hpp"

#include <lua.hpp>

#include <array>

#include "haylen/lua/Binding.hpp"
#include "text/BufferBinding.hpp"
#include "text/DocumentBinding.hpp"
#include "text/LayoutBinding.hpp"
#include "text/LineHeightsBinding.hpp"
#include "text/RangeSetBinding.hpp"
#include "text/RuleHighlighterBinding.hpp"
#include "text/SegmenterBinding.hpp"

namespace haylen::lua::text {

int TextBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"layout", &lua::Binding::native<&LayoutBinding::layout>},
        {"newDocument", &lua::Binding::native<&DocumentBinding::newDocument>},
        {"newBuffer", &lua::Binding::native<&BufferBinding::newBuffer>},
        {"newHighlighter", &lua::Binding::native<&RuleHighlighterBinding::newHighlighter>},
        {"newRangeSet", &lua::Binding::native<&RangeSetBinding::newRangeSet>},
        {"newLineHeights", &lua::Binding::native<&LineHeightsBinding::newLineHeights>},
        {"graphemes", &lua::Binding::native<&SegmenterBinding::graphemes>},
        {"lineBreaks", &lua::Binding::native<&SegmenterBinding::lineBreaks>},
        {"scripts", &lua::Binding::native<&SegmenterBinding::scripts>},
        {"addLanguageSegmenter", &lua::Binding::native<&SegmenterBinding::addLanguageSegmenter>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void TextBinding::install(lua_State* L) {
    LayoutBinding::install(L);
    DocumentBinding::install(L);
    BufferBinding::install(L);
    RuleHighlighterBinding::install(L);
    RangeSetBinding::install(L);
    LineHeightsBinding::install(L);
    SegmenterBinding::install(L);
    lua::Binding::preload(L, "haylen.text", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::text
