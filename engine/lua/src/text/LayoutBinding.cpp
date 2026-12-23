#include "text/LayoutBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <string_view>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Style.hpp"
#include "text/FontBinding.hpp"

namespace haylen::lua::text {

// The layout points to the faces of its font, so the userdata keeps the font or the family in its user value for as long as Lua holds the layout.
int LayoutBinding::layout(lua_State* L) {
    const std::string_view content = lua::Stack::read<std::string_view>(L, 2);
    const haylen::text::Style style = lua::TypeConverter::readTextStyle(L, 3);
    std::shared_ptr<const haylen::text::Layout> laid;
    if (lua_isnil(L, 1)) {
        const std::shared_ptr<haylen::text::Font> font = lua::Runtime::getEngine(L).getService<haylen::text::FontLibrary>().getDefaultFont();
        laid = font->layout(content, style);
        lua::Stack::push(L, font);
        lua_replace(L, 1);
    } else if (lua::Userdata::test<haylen::text::FontFamily>(L, 1) != nullptr) {
        laid = lua::Userdata::check<haylen::text::FontFamily>(L, 1).layout(content, style);
    } else {
        laid = lua::Userdata::check<haylen::text::Font>(L, 1).layout(content, style);
    }

    lua::Userdata::emplace<const haylen::text::Layout>(L, std::move(laid));
    lua::Userdata::setField(L, -1, "font", 1);
    return 1;
}

int LayoutBinding::size(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::text::Layout>(L, 1).size);
    return 1;
}

int LayoutBinding::width(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::text::Layout>(L, 1).size.x);
    return 1;
}

int LayoutBinding::height(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::text::Layout>(L, 1).size.y);
    return 1;
}

int LayoutBinding::lineCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::text::Layout>(L, 1).lineCount);
    return 1;
}

int LayoutBinding::minimumWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::text::Layout>(L, 1).minimumWidth);
    return 1;
}

int LayoutBinding::characterCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::text::Layout>(L, 1).characters.size());
    return 1;
}

int LayoutBinding::waitingForFonts(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::text::Layout>(L, 1).waitingForFonts);
    return 1;
}

void LayoutBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<const haylen::text::Layout>(L)
        .property("size", &lua::Binding::native<&size>)
        .property("width", &lua::Binding::native<&width>)
        .property("height", &lua::Binding::native<&height>)
        .property("lineCount", &lua::Binding::native<&lineCount>)
        .property("minimumWidth", &lua::Binding::native<&minimumWidth>)
        .property("characterCount", &lua::Binding::native<&characterCount>)
        .property("waitingForFonts", &lua::Binding::native<&waitingForFonts>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::text
