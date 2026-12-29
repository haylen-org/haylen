#include "2d/graphics/RichText2DBinding.hpp"

#include <lua.hpp>

#include <string_view>
#include <vector>

#include "2d/graphics/TextPath2DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "text/RichTextBinding.hpp"

namespace haylen::lua::graphics2d {

haylen::math::Color RichText2DBinding::readTint(lua_State* L, int index) {
    haylen::math::Color tint = haylen::math::Color::white();
    if (!lua_isnoneornil(L, index)) {
        lua::Table::readFields(L, index, kTintFields, {lua::text::RichTextBinding::kOptionFields, lua::TypeConverter2D::kDrawOrderFields}, [L, &tint](std::string_view key) { lua::Table::readValue(L, key, tint); });
    }

    return tint;
}

// The fonts of the options go into storage every draw reuses, which lets go of their families once the draw found its text.
haylen::text::RichText& RichText2DBinding::getDrawnText(lua_State* L, int options) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::text::TextPlugin& plugin = engine.getService<haylen::text::TextPlugin>();
    std::vector<haylen::text::TextPlugin::FontName>& fonts = plugin.getDrawnFonts();
    fonts.clear();
    const haylen::text::RichTextOptions read = lua::text::RichTextBinding::readOptions(L, options, {lua::TypeConverter2D::kDrawOrderFields, kTintFields}, &fonts);
    haylen::text::RichText& drawn = plugin.getDrawnText(lua::Stack::read<std::string_view>(L, 1), read, fonts, engine.getClock().getElapsed());
    fonts.clear();
    return drawn;
}

haylen::graphics2d::Renderer2D::RichTextDraw RichText2DBinding::readDraw(lua_State* L, int index) {
    haylen::graphics2d::Renderer2D::RichTextDraw draw{.order = lua::TypeConverter2D::readDrawOrder(L, index, {kDrawFields})};
    if (!lua_isnoneornil(L, index)) {
        // clang-format off
        lua::Table::readFields(L, index, kDrawFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &draw](std::string_view key) {
            if (key == "scale") {
                lua::Table::readValue(L, key, draw.scale);
            } else {
                lua::Table::readValue(L, key, draw.tint);
            }
        });
        // clang-format on
    }

    return draw;
}

// Draws markup with `drawRichText(markup, x, y, options)`, where the options also take the tint and the draw order, and effects follow the time the app has run. A `RichText` of `haylen.text` draws with `drawRichText(richText, x, y, options)`, whose options take the scale, the tint and the draw order.
int RichText2DBinding::drawRichText(lua_State* L) {
    haylen::graphics2d::Renderer2D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
    const haylen::math::Vec2 position{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    if (haylen::text::RichText* kept = lua::Userdata::test<haylen::text::RichText>(L, 1)) {
        renderer.drawRichText(*kept, position, readDraw(L, 4));
        return 0;
    }

    haylen::text::RichText& richText = getDrawnText(L, 4);
    renderer.drawRichText(richText, position, {.order = lua::TypeConverter2D::readDrawOrder(L, 4, {lua::text::RichTextBinding::kOptionFields, kTintFields}), .tint = readTint(L, 4)});
    return 0;
}

// Draws markup or a `RichText` along a text path with `drawRichTextOnPath(text, path, options)`, whose options are those of `drawRichText`.
int RichText2DBinding::drawRichTextOnPath(lua_State* L) {
    haylen::graphics2d::Renderer2D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
    const haylen::graphics2d::TextPath2D& path = lua::Userdata::check<haylen::graphics2d::TextPath2D>(L, 2);
    if (haylen::text::RichText* kept = lua::Userdata::test<haylen::text::RichText>(L, 1)) {
        renderer.drawRichTextOnPath(*kept, path, readDraw(L, 3));
        return 0;
    }

    haylen::text::RichText& richText = getDrawnText(L, 3);
    renderer.drawRichTextOnPath(richText, path, {.order = lua::TypeConverter2D::readDrawOrder(L, 3, {lua::text::RichTextBinding::kOptionFields, kTintFields}), .tint = readTint(L, 3)});
    return 0;
}

// Measures markup with the options of `drawRichText`, whose tint and draw order change nothing.
int RichText2DBinding::measureRichText(lua_State* L) {
    const haylen::math::Vec2 size = getDrawnText(L, 2).getSize();
    lua::Stack::push(L, size.x);
    lua::Stack::push(L, size.y);
    return 2;
}

} // namespace haylen::lua::graphics2d
