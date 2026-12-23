#include "3d/graphics/LensFlares3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <vector>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::LensFlares3D;

std::vector<LensFlares3D::Element> LensFlares3DBinding::readElements(lua_State* L, int index) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    std::vector<LensFlares3D::Element> elements;
    const auto count = static_cast<int>(lua_rawlen(L, table));
    for (int item = 1; item <= count; ++item) {
        lua_rawgeti(L, table, item);
        lua::Table::requireItemType(L, "elements", item, LUA_TTABLE);
        const lua::Options fields(L, -1, {kElementFields});
        LensFlares3D::Element element;
        fields.read("distance", element.distance);
        fields.read("size", element.size);
        fields.read("color", element.color);
        lua_getfield(L, -1, "image");
        if (!lua_isnil(L, -1)) {
            element.image = lua::Stack::read<haylen::graphics::Texture>(L, -1);
        }
        lua_pop(L, 2);
        elements.push_back(element);
    }

    return elements;
}

LensFlares3D::Options LensFlares3DBinding::readOptions(lua_State* L, int index) {
    LensFlares3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFields});
    fields.read("intensity", options.intensity);
    fields.read("occlusionRadius", options.occlusionRadius);
    lua_getfield(L, index, "elements");
    if (!lua_isnil(L, -1)) {
        options.elements = readElements(L, -1);
    }
    lua_pop(L, 1);
    return options;
}

void LensFlares3DBinding::pushOptions(lua_State* L, const LensFlares3D::Options& options) {
    lua_createtable(L, 0, static_cast<int>(kFields.size()));
    lua::Stack::push(L, options.intensity);
    lua_setfield(L, -2, "intensity");
    lua::Stack::push(L, options.occlusionRadius);
    lua_setfield(L, -2, "occlusionRadius");
    pushElements(L, options.elements);
    lua_setfield(L, -2, "elements");
}

int LensFlares3DBinding::create(lua_State* L) {
    const LensFlares3D::Options options = readOptions(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<LensFlares3D>(L, std::make_shared<LensFlares3D>(engine.getGraphics(), options));
    return 1;
}

// Each element reads as a table of its distance, size and color, with its image where it has one.
void LensFlares3DBinding::pushElements(lua_State* L, const std::vector<LensFlares3D::Element>& elements) {
    lua_createtable(L, static_cast<int>(elements.size()), 0);
    for (std::size_t index = 0; index < elements.size(); ++index) {
        const LensFlares3D::Element& element = elements[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, element.distance);
        lua_setfield(L, -2, "distance");
        lua::Stack::push(L, element.size);
        lua_setfield(L, -2, "size");
        lua::Stack::push(L, element.color);
        lua_setfield(L, -2, "color");
        if (element.image.isValid()) {
            lua::Stack::push(L, element.image);
            lua_setfield(L, -2, "image");
        }

        lua_rawseti(L, -2, static_cast<int>(index) + 1);
    }
}

int LensFlares3DBinding::getElements(lua_State* L) {
    pushElements(L, lua::Userdata::check<LensFlares3D>(L, 1).getOptions().elements);
    return 1;
}

int LensFlares3DBinding::setElements(lua_State* L) {
    LensFlares3D& flares = lua::Userdata::check<LensFlares3D>(L, 1);
    LensFlares3D::Options options = flares.getOptions();
    options.elements = readElements(L, 3);
    flares.setOptions(options);
    return 0;
}

void LensFlares3DBinding::install(lua_State* L) {
    lua::PostEffects3D::add<LensFlares3D, LensFlares3D::Options, &readOptions, &pushOptions>(L);
    lua::ClassBuilder<LensFlares3D>(L).property("intensity", &lua::Binding::native<&ViewEffect3DBinding::getOption<LensFlares3D, &LensFlares3D::Options::intensity>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<LensFlares3D, &LensFlares3D::Options::intensity>>).property("occlusionRadius", &lua::Binding::native<&ViewEffect3DBinding::getOption<LensFlares3D, &LensFlares3D::Options::occlusionRadius>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<LensFlares3D, &LensFlares3D::Options::occlusionRadius>>).property("elements", &lua::Binding::native<&getElements>, &lua::Binding::native<&setElements>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<LensFlares3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<LensFlares3D>>).install();
}

} // namespace haylen::lua::graphics3d
