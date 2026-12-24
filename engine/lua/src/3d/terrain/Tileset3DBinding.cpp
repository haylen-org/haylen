#include "3d/terrain/Tileset3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/graphics/Model3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::terrain3d {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::Model3D;
using haylen::terrain3d::TileMap3D;
using haylen::terrain3d::Tileset3D;

std::int32_t Tileset3DBinding::readTile(lua_State* L, int index, const Tileset3D& tileset) {
    if (lua_isnoneornil(L, index)) {
        return TileMap3D::Tile::kEmpty;
    }
    if (lua_type(L, index) == LUA_TSTRING) {
        return tileset.requireTile(lua::Stack::read<std::string_view>(L, index));
    }

    return lua::Stack::read<std::int32_t>(L, index);
}

void Tileset3DBinding::readValues(const lua::Options& fields, Tileset3D::Tile& tile) {
    fields.read("castsShadows", tile.castsShadows);
    fields.read("collider", tile.collider);
    fields.read("friction", tile.friction);
    fields.read("restitution", tile.restitution);
    fields.read("navigable", tile.navigable);
    fields.read("area", tile.area);
}

std::shared_ptr<const MeshData3D> Tileset3DBinding::readMesh(lua_State* L, const lua::Options& fields, const char* field) {
    if (!fields.push(field)) {
        return nullptr;
    }

    auto mesh = std::make_shared<const MeshData3D>(lua::Userdata::check<MeshData3D>(L, -1));
    lua_pop(L, 1);
    return mesh;
}

// The transform of the options places the tile over the rotation and the scale that the node has in the model.
void Tileset3DBinding::readModel(const lua::Options& fields, const Model3D& model, Tileset3D::Tile& tile) {
    std::string node = tile.name;
    std::string colliderNode;
    std::string navigationNode;
    fields.read("node", node);
    fields.read("colliderNode", colliderNode);
    fields.read("navigationNode", navigationNode);

    const std::string name = tile.name.empty() ? node : tile.name;
    const haylen::math::Mat4 transform = tile.transform;
    tile = Tileset3D::makeTile(model, Tileset3D::findNode(model, node), std::move(tile));
    tile.name = name;
    tile.transform = transform * tile.transform;
    if (!colliderNode.empty()) {
        tile.colliderMesh = Tileset3D::makeMesh(model, Tileset3D::findNode(model, colliderNode));
    }
    if (!navigationNode.empty()) {
        tile.navigationMesh = Tileset3D::makeMesh(model, Tileset3D::findNode(model, navigationNode));
    }
}

Tileset3D::Tile Tileset3DBinding::readOptions(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    luaL_checktype(L, table, LUA_TTABLE);
    const lua::Options fields(L, table, {kTileFields, kValueFields});
    Tileset3D::Tile tile;
    fields.read("name", tile.name);
    fields.read("transform", tile.transform);
    readValues(fields, tile);
    tile.colliderMesh = readMesh(L, fields, "colliderMesh");
    tile.navigationMesh = readMesh(L, fields, "navigationMesh");

    std::optional<Model3D> model;
    fields.read("model", model);
    const bool draws = fields.push("mesh");
    if (draws) {
        lua_pop(L, 1);
    }
    if (model && draws) {
        throw std::invalid_argument("A tile takes its mesh from \"mesh\" or from a node of \"model\", not from both.");
    }
    if (model) {
        readModel(fields, *model, tile);
        return tile;
    }

    for (const char* field : {"node", "colliderNode", "navigationNode"}) {
        if (fields.push(field)) {
            throw std::invalid_argument("The options \"node\", \"colliderNode\" and \"navigationNode\" name nodes of the option \"model\", which the tile lacks.");
        }
    }

    fields.read("mesh", tile.mesh);
    if (fields.push("materials")) {
        tile.materials = lua::graphics3d::RenderWorld3DBinding::readMaterials(L, -1, "materials");
        lua_pop(L, 1);
    }
    return tile;
}

int Tileset3DBinding::newTileset(lua_State* L) {
    auto tileset = std::make_shared<Tileset3D>();
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, 1));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, 1, item);
            static_cast<void>(tileset->addTile(readOptions(L, -1)));
            lua_pop(L, 1);
        }
    }

    lua::Userdata::emplace<Tileset3D>(L, std::move(tileset));
    return 1;
}

int Tileset3DBinding::addTile(lua_State* L) {
    Tileset3D& tileset = lua::Userdata::check<Tileset3D>(L, 1);
    lua_pushinteger(L, tileset.addTile(readOptions(L, 2)));
    return 1;
}

int Tileset3DBinding::setTile(lua_State* L) {
    Tileset3D& tileset = lua::Userdata::check<Tileset3D>(L, 1);
    tileset.setTile(readTile(L, 2, tileset), readOptions(L, 3));
    return 0;
}

int Tileset3DBinding::addModel(lua_State* L) {
    Tileset3D& tileset = lua::Userdata::check<Tileset3D>(L, 1);
    Tileset3D::Tile values;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kValueFields})) {
        readValues(*fields, values);
    }

    tileset.addModel(lua::Userdata::check<Model3D>(L, 2), values);
    return 0;
}

void Tileset3DBinding::pushMesh(lua_State* L, const std::shared_ptr<const MeshData3D>& mesh, const char* field) {
    if (mesh) {
        lua::Userdata::emplace<MeshData3D>(L, std::make_shared<MeshData3D>(*mesh));
        lua_setfield(L, -2, field);
    }
}

void Tileset3DBinding::pushTile(lua_State* L, const Tileset3D::Tile& tile) {
    lua_createtable(L, 0, 12);
    if (tile.mesh.isValid()) {
        lua::Stack::push(L, tile.mesh);
        lua_setfield(L, -2, "mesh");
    }

    lua_createtable(L, static_cast<int>(tile.materials.size()), 0);
    lua_Integer slot = 0;
    for (const Material3D& material : tile.materials) {
        lua::Stack::push(L, material);
        lua_rawseti(L, -2, ++slot);
    }
    lua_setfield(L, -2, "materials");

    pushMesh(L, tile.colliderMesh, "colliderMesh");
    pushMesh(L, tile.navigationMesh, "navigationMesh");
    lua::Stack::push(L, tile.name);
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, tile.transform);
    lua_setfield(L, -2, "transform");
    lua::Stack::push(L, tile.castsShadows);
    lua_setfield(L, -2, "castsShadows");
    lua::Stack::push(L, tile.collider);
    lua_setfield(L, -2, "collider");
    lua::Stack::push(L, tile.friction);
    lua_setfield(L, -2, "friction");
    lua::Stack::push(L, tile.restitution);
    lua_setfield(L, -2, "restitution");
    lua::Stack::push(L, tile.navigable);
    lua_setfield(L, -2, "navigable");
    lua::Stack::push(L, tile.area);
    lua_setfield(L, -2, "area");
}

int Tileset3DBinding::getTile(lua_State* L) {
    const Tileset3D& tileset = lua::Userdata::check<Tileset3D>(L, 1);
    pushTile(L, tileset.getTile(readTile(L, 2, tileset)));
    return 1;
}

int Tileset3DBinding::findTile(lua_State* L) {
    const std::optional<std::int32_t> number = lua::Userdata::check<Tileset3D>(L, 1).findTile(lua::Stack::read<std::string_view>(L, 2));
    if (!number) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushinteger(L, *number);
    return 1;
}

int Tileset3DBinding::getTileCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<Tileset3D>(L, 1).size()));
    return 1;
}

int Tileset3DBinding::getRevision(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<Tileset3D>(L, 1).getRevision()));
    return 1;
}

void Tileset3DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newTileset>);
    lua_setfield(L, -2, "newTileset");
}

void Tileset3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Tileset3D>(L).function("addTile", &lua::Binding::native<&addTile>).function("setTile", &lua::Binding::native<&setTile>).function("addModel", &lua::Binding::native<&addModel>).function("tile", &lua::Binding::native<&getTile>).function("findTile", &lua::Binding::native<&findTile>).property("tileCount", &lua::Binding::native<&getTileCount>).property("revision", &lua::Binding::native<&getRevision>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Tileset3D>>).install();
    lua::RegisteredObjects::add<Tileset3D>(L);
}

} // namespace haylen::lua::terrain3d
