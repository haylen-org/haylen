#include "text/TextBinding.hpp"

#include <lua.hpp>

#include <array>

#include "haylen/lua/Binding.hpp"
#include "text/BufferBinding.hpp"
#include "text/DocumentBinding.hpp"
#include "text/FontBinding.hpp"
#include "text/LayoutBinding.hpp"
#include "text/LineHeightsBinding.hpp"
#include "text/RangeSetBinding.hpp"
#include "text/RichTextBinding.hpp"
#include "text/RuleHighlighterBinding.hpp"
#include "text/SegmenterBinding.hpp"

namespace haylen::lua::text {

void TextBinding::pushFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"layout", &lua::Binding::native<&LayoutBinding::layout>}, {"newDocument", &lua::Binding::native<&DocumentBinding::newDocument>}, {"newBuffer", &lua::Binding::native<&BufferBinding::newBuffer>}, {"newHighlighter", &lua::Binding::native<&RuleHighlighterBinding::newHighlighter>}, {"newRangeSet", &lua::Binding::native<&RangeSetBinding::newRangeSet>}, {"newLineHeights", &lua::Binding::native<&LineHeightsBinding::newLineHeights>}, {"graphemes", &lua::Binding::native<&SegmenterBinding::graphemes>}, {"lineBreaks", &lua::Binding::native<&SegmenterBinding::lineBreaks>}, {"scripts", &lua::Binding::native<&SegmenterBinding::scripts>}, {"addLanguageSegmenter", &lua::Binding::native<&SegmenterBinding::addLanguageSegmenter>}, {"newRichText", &lua::Binding::native<&RichTextBinding::newRichText>}, {"escapeRichText", &lua::Binding::native<&RichTextBinding::escapeRichText>},
        {"addEffect", &lua::Binding::native<&RichTextBinding::addEffect>}, {"addIcon", &lua::Binding::native<&RichTextBinding::addIcon>}, {"effectNames", &lua::Binding::native<&RichTextBinding::effectNames>}, {"defaultFont", &lua::Binding::native<&FontBinding::defaultFont>}, {"newFontFamily", &lua::Binding::native<&FontBinding::newFontFamily>}, {"systemFonts", &lua::Binding::native<&FontBinding::systemFonts>}, {"addFontFamily", &lua::Binding::native<&FontBinding::addFontFamily>}, {"fontFamily", &lua::Binding::native<&FontBinding::fontFamily>}, {"fontFamilyNames", &lua::Binding::native<&FontBinding::fontFamilyNames>}, {"newBitmapFont", &lua::Binding::native<&FontBinding::newBitmapFont>}, {"newGridFont", &lua::Binding::native<&FontBinding::newGridFont>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
}

void TextBinding::install(lua_State* L) {
    FontBinding::install(L);
    LayoutBinding::install(L);
    DocumentBinding::install(L);
    BufferBinding::install(L);
    RuleHighlighterBinding::install(L);
    RangeSetBinding::install(L);
    LineHeightsBinding::install(L);
    SegmenterBinding::install(L);
    RichTextBinding::install(L);
}

} // namespace haylen::lua::text
