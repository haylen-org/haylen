#include "3d/terrain/TerrainSurface3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <memory>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/terrain/Terrain3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::terrain3d {

using haylen::terrain3d::Terrain3D;
using haylen::terrain3d::TerrainSurface3D;

// The options start from the ones given, so a change keeps every option it leaves out.
TerrainSurface3D::Options TerrainSurface3DBinding::readOptions(lua_State* L, int index, TerrainSurface3D::Options options) {
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kFields, {}, [L, &options](std::string_view key) {
        if (key == "layers") {
            readLayers(L, options);
        } else if (key == "blendDepth") {
            lua::Table::readValue(L, key, options.blendDepth);
        } else if (key == "slopeStart") {
            lua::Table::readValue(L, key, options.slopeStart);
        } else if (key == "slopeFinish") {
            lua::Table::readValue(L, key, options.slopeFinish);
        } else if (key == "farStart") {
            lua::Table::readValue(L, key, options.farStart);
        } else if (key == "farFinish") {
            lua::Table::readValue(L, key, options.farFinish);
        } else if (key == "farScale") {
            lua::Table::readValue(L, key, options.farScale);
        } else {
            lua::Table::readValue(L, key, options.stochasticCell);
        }
    });
    // clang-format on
    return options;
}

// Reads the list of layers on top of the stack, each a table of the look of one paint layer.
void TerrainSurface3DBinding::readLayers(lua_State* L, TerrainSurface3D::Options& options) {
    lua::Table::requireType(L, "layers", LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    options.layers.clear();
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, -1, place);
        lua::Table::requireItemType(L, "layers", place, LUA_TTABLE);
        TerrainSurface3D::Layer layer;
        const lua::Options fields(L, -1, {kLayerFields});
        fields.read("tile", layer.tile);
        fields.read("roughness", layer.roughness);
        fields.read("metallic", layer.metallic);
        fields.read("normalStrength", layer.normalStrength);
        options.layers.push_back(layer);
        lua_pop(L, 1);
    }
}

int TerrainSurface3DBinding::newSurface(lua_State* L) {
    lua::Userdata::emplace<TerrainSurface3D>(L, readOptions(L, 1, {}));
    return 1;
}

int TerrainSurface3DBinding::update(lua_State* L) {
    TerrainSurface3D& surface = lua::Userdata::check<TerrainSurface3D>(L, 1);
    const std::shared_ptr<Terrain3D>& terrain = lua::Userdata::checkShared<Terrain3D>(L, 2);
    haylen::graphics3d::Material3D& material = lua::Userdata::check<haylen::graphics3d::Material3D>(L, 3);
    surface.update(lua::Runtime::getEngine(L).getGraphics(), terrain, material);
    return 0;
}

int TerrainSurface3DBinding::setOptions(lua_State* L) {
    TerrainSurface3D& surface = lua::Userdata::check<TerrainSurface3D>(L, 1);
    surface.setOptions(readOptions(L, 2, surface.getOptions()));
    return 0;
}

int TerrainSurface3DBinding::lowWeights(lua_State* L) {
    const graphics::Texture& texture = lua::Userdata::check<TerrainSurface3D>(L, 1).getLowWeights();
    if (!texture.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, texture);
    return 1;
}

int TerrainSurface3DBinding::highWeights(lua_State* L) {
    const graphics::Texture& texture = lua::Userdata::check<TerrainSurface3D>(L, 1).getHighWeights();
    if (!texture.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, texture);
    return 1;
}

void TerrainSurface3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newSurface", &lua::Binding::native<&newSurface>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void TerrainSurface3DBinding::install(lua_State* L) {
    lua::ClassBuilder<TerrainSurface3D>(L).function("update", &lua::Binding::native<&update>).function("setOptions", &lua::Binding::native<&setOptions>).property("lowWeights", &lua::Binding::native<&lowWeights>).property("highWeights", &lua::Binding::native<&highWeights>).install();
}

} // namespace haylen::lua::terrain3d
