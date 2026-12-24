#include "3d/terrain/TerrainComponent3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/physics/Vehicle3DBinding.hpp"
#include "3d/terrain/Terrain3DBinding.hpp"
#include "3d/terrain/TerrainTiles3DBinding.hpp"
#include "3d/terrain/TileMap3DBinding.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::terrain3d {

using haylen::terrain3d::Terrain3D;
using haylen::terrain3d::TerrainTiles3D;
using haylen::terrain3d::TileMap3D;

haylen::terrain3d::Terrain3DPlugin& TerrainComponent3DBinding::getPlugin(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::terrain3d::Terrain3DPlugin>();
}

int TerrainComponent3DBinding::setTerrain(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    getPlugin(L).setTerrain(component, lua_isnoneornil(L, 2) ? nullptr : lua::Userdata::checkShared<Terrain3D>(L, 2));
    return 0;
}

int TerrainComponent3DBinding::setTiles(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    getPlugin(L).setTiles(component, lua_isnoneornil(L, 2) ? nullptr : lua::Userdata::checkShared<TerrainTiles3D>(L, 2));
    return 0;
}

int TerrainComponent3DBinding::setMaterial(lua_State* L) {
    getPlugin(L).setMaterial(lua::Userdata::check<haylen::nodes::Component>(L, 1), lua::Userdata::check<haylen::graphics3d::Material3D>(L, 2));
    return 0;
}

int TerrainComponent3DBinding::getTerrain(lua_State* L) {
    std::shared_ptr<Terrain3D> terrain = getPlugin(L).getTerrain(lua::Userdata::check<haylen::nodes::Component>(L, 1));
    if (!terrain) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<Terrain3D>(L, std::move(terrain));
    return 1;
}

int TerrainComponent3DBinding::getTiles(lua_State* L) {
    std::shared_ptr<TerrainTiles3D> tiles = getPlugin(L).getTiles(lua::Userdata::check<haylen::nodes::Component>(L, 1));
    if (!tiles) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<TerrainTiles3D>(L, std::move(tiles));
    return 1;
}

int TerrainComponent3DBinding::getMaterial(lua_State* L) {
    haylen::graphics3d::Material3D material = getPlugin(L).getMaterial(lua::Userdata::check<haylen::nodes::Component>(L, 1));
    if (!material.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::graphics3d::Material3D>(L, std::move(material));
    return 1;
}

int TerrainComponent3DBinding::setTileMap(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    getPlugin(L).setTileMap(component, lua_isnoneornil(L, 2) ? nullptr : lua::Userdata::checkShared<TileMap3D>(L, 2));
    return 0;
}

int TerrainComponent3DBinding::getTileMap(lua_State* L) {
    std::shared_ptr<TileMap3D> map = getPlugin(L).getTileMap(lua::Userdata::check<haylen::nodes::Component>(L, 1));
    if (!map) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<TileMap3D>(L, std::move(map));
    return 1;
}

int TerrainComponent3DBinding::getBodies(lua_State* L) {
    const std::vector<haylen::physics3d::Body3D> bodies = getPlugin(L).getBodies(lua::Userdata::check<haylen::nodes::Component>(L, 1));
    lua_createtable(L, static_cast<int>(bodies.size()), 0);
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        lua::physics3d::Vehicle3DBinding::pushBody(L, bodies[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void TerrainComponent3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"setTerrain", &lua::Binding::native<&setTerrain>},
        {"setTiles", &lua::Binding::native<&setTiles>},
        {"setTileMap", &lua::Binding::native<&setTileMap>},
        {"tileMap", &lua::Binding::native<&getTileMap>},
        {"setMaterial", &lua::Binding::native<&setMaterial>},
        {"terrain", &lua::Binding::native<&getTerrain>},
        {"tiles", &lua::Binding::native<&getTiles>},
        {"material", &lua::Binding::native<&getMaterial>},
        {"bodies", &lua::Binding::native<&getBodies>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::terrain3d
