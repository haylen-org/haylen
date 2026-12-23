#include "3d/graphics/Text3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <string>
#include <utility>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "3d/graphics/TextPath3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"
#include "text/ColorRunReader.hpp"
#include "text/FontBinding.hpp"
#include "text/RichTextType.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Text3D;
using haylen::graphics3d::TextPath3D;

int Text3DBinding::addText(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields, Billboard3DBinding::kFields});

    Text3D::Options options;
    fields.read("text", options.text);
    if (fields.push("font")) {
        options.family = lua::text::FontBinding::readFamily(L, -1);
        lua_pop(L, 1);
    }

    if (fields.push("style")) {
        readStyle(L, lua_gettop(L), options);
        lua_pop(L, 1);
    }

    if (fields.push("richText")) {
        options.richText = lua::Userdata::checkShared<haylen::text::RichText>(L, -1);
        lua_pop(L, 1);
    }

    if (fields.push("path")) {
        options.path = lua::Userdata::check<TextPath3D>(L, -1);
        lua_pop(L, 1);
    }

    fields.read("anchor", options.anchor);
    fields.read("color", options.color);
    fields.read("transform", options.transform);
    fields.read("followsTextScale", options.followsTextScale);
    fields.read("followsContrast", options.followsContrast);
    Billboard3DBinding::read(fields, options.billboard);
    return Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().createText(std::move(options)));
}

void Text3DBinding::readStyle(lua_State* L, int index, Text3D::Options& options) {
    options.style = lua::TypeConverter::readTextStyle(L, index, {lua::text::ColorRunReader::kFields});
    options.colors.clear();
    lua::text::ColorRunReader::read(L, index, options.colors);
}

int Text3DBinding::getText(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Text3D>(L, 1).getOptions().text);
    return 1;
}

int Text3DBinding::setText(lua_State* L) {
    lua::Userdata::check<Text3D>(L, 1).setText(lua::Stack::read<std::string>(L, 3));
    return 0;
}

int Text3DBinding::getFont(lua_State* L) {
    const std::shared_ptr<haylen::text::FontFamily>& family = lua::Userdata::check<Text3D>(L, 1).getOptions().family;
    if (!family) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, family);
    return 1;
}

int Text3DBinding::setFont(lua_State* L) {
    Text3D& text = lua::Userdata::check<Text3D>(L, 1);
    Text3D::Options options = text.getOptions();
    options.family = lua_isnil(L, 3) ? nullptr : lua::text::FontBinding::readFamily(L, 3);
    text.setOptions(std::move(options));
    return 0;
}

int Text3DBinding::getRichText(lua_State* L) {
    const std::shared_ptr<haylen::text::RichText>& rich = lua::Userdata::check<Text3D>(L, 1).getOptions().richText;
    if (!rich) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, rich);
    return 1;
}

int Text3DBinding::setRichText(lua_State* L) {
    Text3D& text = lua::Userdata::check<Text3D>(L, 1);
    Text3D::Options options = text.getOptions();
    options.richText = lua_isnil(L, 3) ? nullptr : lua::Userdata::checkShared<haylen::text::RichText>(L, 3);
    text.setOptions(std::move(options));
    return 0;
}

int Text3DBinding::getPath(lua_State* L) {
    const std::optional<TextPath3D>& path = lua::Userdata::check<Text3D>(L, 1).getOptions().path;
    if (!path) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<TextPath3D>(L, *path);
    return 1;
}

int Text3DBinding::setPath(lua_State* L) {
    Text3D& text = lua::Userdata::check<Text3D>(L, 1);
    Text3D::Options options = text.getOptions();
    options.path.reset();
    if (!lua_isnil(L, 3)) {
        options.path = lua::Userdata::check<TextPath3D>(L, 3);
    }

    text.setOptions(std::move(options));
    return 0;
}

// Draws the text in another style with `text:setStyle(style)`, which takes the place of the whole style and its colors.
int Text3DBinding::setStyle(lua_State* L) {
    Text3D& text = lua::Userdata::check<Text3D>(L, 1);
    Text3D::Options options = text.getOptions();
    readStyle(L, 2, options);
    text.setOptions(std::move(options));
    return 0;
}

int Text3DBinding::setComponentFont(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setFamily(component, lua::text::FontBinding::readFamily(L, 2));
    return 0;
}

void Text3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Text3D> builder(L);
    builder.property("text", &lua::Binding::native<&getText>, &lua::Binding::native<&setText>);
    builder.property("font", &lua::Binding::native<&getFont>, &lua::Binding::native<&setFont>);
    builder.property("richText", &lua::Binding::native<&getRichText>, &lua::Binding::native<&setRichText>);
    builder.property("path", &lua::Binding::native<&getPath>, &lua::Binding::native<&setPath>);
    Billboard3DBinding::addOption<Text3D, &Text3D::Options::anchor>(builder, "anchor");
    Billboard3DBinding::addOption<Text3D, &Text3D::Options::followsTextScale>(builder, "followsTextScale");
    Billboard3DBinding::addOption<Text3D, &Text3D::Options::followsContrast>(builder, "followsContrast");
    builder.function("setStyle", &lua::Binding::native<&setStyle>);
    Billboard3DBinding::addProperties(builder);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Text3D>>).install();
    lua::RenderParts3D::add<Text3D>(L);
}

} // namespace haylen::lua::graphics3d
