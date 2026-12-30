#include "3d/terrain/Terrain3DBinding.hpp"

#include <array>
#include <lua.hpp>
#include <optional>

#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/navigation/SourceGeometry3DBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/terrain/TerrainComponent3DBinding.hpp"
#include "3d/terrain/TerrainStream3DBinding.hpp"
#include "3d/terrain/TerrainSurface3DBinding.hpp"
#include "3d/terrain/TerrainTiles3DBinding.hpp"
#include "3d/terrain/TileMap3DBinding.hpp"
#include "3d/terrain/Tileset3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/terrain/TerrainScatter3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/Geometry3DBinding.hpp"

namespace haylen::lua::terrain3d {

using haylen::terrain3d::Terrain3D;
using haylen::terrain3d::TerrainLod3D;
using haylen::terrain3d::TerrainScatter3D;

Terrain3D::Options Terrain3DBinding::readOptions(lua_State* L, int index) {
    Terrain3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kOptionFields});
    fields.read("resolution", options.resolution);
    fields.read("size", options.size);
    fields.read("height", options.height);
    fields.read("position", options.position);
    fields.read("chunkCells", options.chunkCells);
    fields.read("layers", options.layers);
    fields.read("densityMaps", options.densityMaps);
    return options;
}

TerrainLod3D::Options Terrain3DBinding::readLodOptions(lua_State* L, int index) {
    TerrainLod3D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLodFields});
    fields.read("lodDistance", options.lodDistance);
    return options;
}

int Terrain3DBinding::readLayer(lua_State* L, int index) {
    const auto layer = lua::Stack::read<lua_Integer>(L, index);
    if (layer < 1 || layer > Terrain3D::kMaxLayers) {
        throw std::invalid_argument(std::format("Paint layers and density maps count from 1, so {} names none.", layer));
    }

    return static_cast<int>(layer - 1);
}

void Terrain3DBinding::pushChunks(lua_State* L, std::span<const TerrainLod3D::Tile> tiles, std::span<const TerrainLod3D::Chunk> chunks) {
    lua_createtable(L, static_cast<int>(chunks.size()), 0);
    for (std::size_t index = 0; index < chunks.size(); ++index) {
        const TerrainLod3D::Chunk& chunk = chunks[index];
        const TerrainLod3D::Tile& tile = tiles[chunk.tile];
        lua_createtable(L, 0, 9);
        lua_createtable(L, 0, 2);
        lua_pushinteger(L, tile.column);
        lua_setfield(L, -2, "column");
        lua_pushinteger(L, tile.row);
        lua_setfield(L, -2, "row");
        lua_setfield(L, -2, "tile");
        lua_pushinteger(L, chunk.level);
        lua_setfield(L, -2, "level");
        lua_pushinteger(L, chunk.column);
        lua_setfield(L, -2, "column");
        lua_pushinteger(L, chunk.row);
        lua_setfield(L, -2, "row");
        lua_pushinteger(L, chunk.stitches);
        lua_setfield(L, -2, "stitches");
        lua_pushinteger(L, chunk.finerEdges);
        lua_setfield(L, -2, "finerEdges");
        lua::Stack::push(L, chunk.bounds);
        lua_setfield(L, -2, "bounds");
        lua_pushinteger(L, chunk.revision);
        lua_setfield(L, -2, "revision");
        lua::Stack::push(L, TerrainLod3D::getOrigin(*tile.terrain, chunk));
        lua_setfield(L, -2, "origin");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

TerrainLod3D::Chunk Terrain3DBinding::readChunk(lua_State* L, int index, std::span<const TerrainLod3D::Tile> tiles) {
    luaL_checktype(L, index, LUA_TTABLE);
    TerrainLod3D::Chunk chunk;
    lua_Integer stitches = 0;
    int tileColumn = 0;
    int tileRow = 0;
    const lua::Options fields = lua::Options::unchecked(L, index);
    fields.read("level", chunk.level);
    fields.read("column", chunk.column);
    fields.read("row", chunk.row);
    fields.read("stitches", stitches);
    if (lua_getfield(L, index, "tile") == LUA_TTABLE) {
        const lua::Options tileFields = lua::Options::unchecked(L, -1);
        tileFields.read("column", tileColumn);
        tileFields.read("row", tileRow);
    }
    lua_pop(L, 1);

    if (stitches < 0 || stitches > 15) {
        throw std::invalid_argument("The \"stitches\" of a terrain chunk are the edges that meet a coarser chunk, a whole number from 0 to 15.");
    }
    chunk.stitches = static_cast<std::uint8_t>(stitches);

    for (std::size_t tile = 0; tile < tiles.size(); ++tile) {
        if (tiles[tile].column != tileColumn || tiles[tile].row != tileRow) {
            continue;
        }

        const Terrain3D& terrain = *tiles[tile].terrain;
        if (chunk.level < 0 || chunk.level >= terrain.getLevelCount() || chunk.column < 0 || chunk.row < 0 || chunk.column >= terrain.getChunksPerSide(chunk.level) || chunk.row >= terrain.getChunksPerSide(chunk.level)) {
            throw std::invalid_argument(std::format("The terrain has no chunk of level {} at column {} and row {}. Pass a chunk that \"selectChunks\" returned.", chunk.level, chunk.column, chunk.row));
        }

        chunk.tile = tile;
        return chunk;
    }

    throw std::invalid_argument(std::format("No tile lies at column {} and row {}, so it has no chunk to build.", tileColumn, tileRow));
}

void Terrain3DBinding::pushChunkMesh(lua_State* L, std::span<const TerrainLod3D::Tile> tiles, const TerrainLod3D::Chunk& chunk) {
    const haylen::graphics3d::MeshData3D data = TerrainLod3D::buildMesh(tiles, chunk);
    haylen::graphics3d::Mesh3D mesh = haylen::graphics3d::Mesh3D::create(lua::Runtime::getEngine(L).getGraphics(), data, {.contour = false});
    lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(L, std::move(mesh));
}

// Makes a terrain with `newTerrain([{resolution, size, height, position, chunkCells, layers, densityMaps}])`.
int Terrain3DBinding::newTerrain(lua_State* L) {
    lua::Userdata::emplace<Terrain3D>(L, std::make_shared<Terrain3D>(readOptions(L, 1)));
    return 1;
}

// Takes the heights with `setHeights(heights[, {format}])`: a float buffer or a list of numbers in meters, or bytes of samples of 16 bits, whose 65535 reaches the height of the terrain, or of floats of 32 bits in meters, as `format` says, `uint16` by default.
int Terrain3DBinding::setHeights(lua_State* L) {
    Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    if (lua_istable(L, 2)) {
        std::vector<float> heights;
        lua::core::FloatBufferBinding::readNumbers(L, 2, "heights", heights);
        terrain.setHeights(heights);
        return 0;
    }
    if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, 2)) {
        terrain.setHeights(buffer->getValues());
        return 0;
    }

    Terrain3D::HeightFormat format = Terrain3D::HeightFormat::Uint16;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kHeightFields});
        fields.read("format", format);
    }

    terrain.setHeights(readBytes(L, 2), format);
    return 0;
}

std::span<const std::uint8_t> Terrain3DBinding::readBytes(lua_State* L, int index) {
    const std::string_view bytes = lua::TypeConverter::readBytes(L, index);
    return {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()};
}

void Terrain3DBinding::pushBytes(lua_State* L, std::span<const std::uint8_t> bytes) {
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

int Terrain3DBinding::getWeights(lua_State* L) {
    pushBytes(L, lua::Userdata::check<Terrain3D>(L, 1).getWeights());
    return 1;
}

int Terrain3DBinding::setWeights(lua_State* L) {
    lua::Userdata::check<Terrain3D>(L, 1).setWeights(readBytes(L, 2));
    return 0;
}

int Terrain3DBinding::getDensityValues(lua_State* L) {
    pushBytes(L, lua::Userdata::check<Terrain3D>(L, 1).getDensityValues());
    return 1;
}

int Terrain3DBinding::setDensityValues(lua_State* L) {
    lua::Userdata::check<Terrain3D>(L, 1).setDensityValues(readBytes(L, 2));
    return 0;
}

int Terrain3DBinding::getHoles(lua_State* L) {
    pushBytes(L, lua::Userdata::check<Terrain3D>(L, 1).getHoles());
    return 1;
}

int Terrain3DBinding::setHoles(lua_State* L) {
    lua::Userdata::check<Terrain3D>(L, 1).setHoles(readBytes(L, 2));
    return 0;
}

int Terrain3DBinding::getHeights(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const std::span<const float> heights = terrain.getHeights();
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(heights.size());
    buffer->set(0, heights);
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

int Terrain3DBinding::sample(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    lua::Stack::push(L, terrain.getSample(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3)));
    return 1;
}

int Terrain3DBinding::setSample(lua_State* L) {
    lua::Userdata::check<Terrain3D>(L, 1).setSample(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<float>(L, 4));
    return 0;
}

int Terrain3DBinding::setHole(lua_State* L) {
    lua::Userdata::check<Terrain3D>(L, 1).setHole(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3), lua_isnone(L, 4) || lua_toboolean(L, 4) != 0);
    return 0;
}

int Terrain3DBinding::isHole(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    lua::Stack::push(L, terrain.isHole(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3)));
    return 1;
}

int Terrain3DBinding::heightAt(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const std::optional<float> value = terrain.getHeight(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3));
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *value);
    return 1;
}

int Terrain3DBinding::normalAt(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const std::optional<haylen::math::Vec3> value = terrain.getNormal(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3));
    if (!value) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *value);
    return 1;
}

int Terrain3DBinding::raycast(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    lua::math::Geometry3DBinding::pushHit(L, terrain.raycast(lua::Stack::read<haylen::math::Ray3D>(L, 2)));
    return 1;
}

// Applies a brush with `applyBrush({kind, center, radius, strength, falloff, target, layer, undo})` and returns the edit that `undo` takes when the option `undo` asks for it.
int Terrain3DBinding::applyBrush(lua_State* L) {
    Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kBrushFields});
    Terrain3D::Brush brush;
    haylen::math::Vec3 center{};
    fields.read("kind", brush.kind);
    fields.read("center", center);
    fields.read("radius", brush.radius);
    fields.read("strength", brush.strength);
    fields.read("falloff", brush.falloff);
    fields.read("target", brush.target);
    if (lua_getfield(L, 2, "layer") != LUA_TNIL) {
        brush.layer = readLayer(L, -1);
    }
    lua_pop(L, 1);

    brush.center = {center.x, center.z};
    bool undoable = false;
    fields.read("undo", undoable);
    if (!undoable) {
        terrain.applyBrush(brush);
        return 0;
    }

    terrain.applyBrush(brush, &lua::Userdata::emplace<Terrain3D::Edit>(L));
    return 1;
}

int Terrain3DBinding::readRegion(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const lua::Options fields(L, 2, {std::span(kRegionFields).first(4)});
    Terrain3D::Block region;
    fields.read("column", region.column);
    fields.read("row", region.row);
    fields.read("columns", region.columns);
    fields.read("rows", region.rows);
    lua::Userdata::emplace<Terrain3D::Edit>(L, terrain.readRegion(region));
    return 1;
}

int Terrain3DBinding::writeRegion(lua_State* L) {
    Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const lua::Options fields(L, 2, {kRegionFields});
    Terrain3D::Edit region;
    fields.read("column", region.column);
    fields.read("row", region.row);
    fields.read("columns", region.columns);
    fields.read("rows", region.rows);
    if (fields.push("heights")) {
        if (const auto* const buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, -1)) {
            region.heights.assign(buffer->getValues().begin(), buffer->getValues().end());
        } else {
            region.heights = lua::Stack::read<std::vector<float>>(L, -1);
        }

        lua_pop(L, 1);
    }

    readRegionBytes(L, fields, "weights", region.weights);
    readRegionBytes(L, fields, "densityValues", region.density);
    readRegionBytes(L, fields, "holes", region.holes);
    bool undoable = false;
    fields.read("undo", undoable);
    if (!undoable) {
        terrain.writeRegion(region);
        return 0;
    }

    terrain.writeRegion(region, &lua::Userdata::emplace<Terrain3D::Edit>(L));
    return 1;
}

void Terrain3DBinding::readRegionBytes(lua_State* L, const lua::Options& fields, const char* name, std::vector<std::uint8_t>& bytes) {
    if (fields.push(name)) {
        const std::span<const std::uint8_t> given = readBytes(L, lua_gettop(L));
        bytes.assign(given.begin(), given.end());
        lua_pop(L, 1);
    }
}

int Terrain3DBinding::undo(lua_State* L) {
    Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const Terrain3D::Edit& edit = lua::Userdata::check<Terrain3D::Edit>(L, 2);
    lua::Userdata::emplace<Terrain3D::Edit>(L, terrain.undo(edit));
    return 1;
}

int Terrain3DBinding::weight(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    lua_pushinteger(L, terrain.getWeight(readLayer(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4)));
    return 1;
}

int Terrain3DBinding::density(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    lua_pushinteger(L, terrain.getDensity(readLayer(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4)));
    return 1;
}

int Terrain3DBinding::setDensity(lua_State* L) {
    Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const auto value = lua::Stack::read<lua_Integer>(L, 5);
    if (value < 0 || value > Terrain3D::kFullWeight) {
        throw std::invalid_argument("A value of a density map is a whole number from 0 to 255.");
    }

    terrain.setDensity(readLayer(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4), static_cast<std::uint8_t>(value));
    return 0;
}

int Terrain3DBinding::sampleDensity(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    lua::Stack::push(L, terrain.sampleDensity(readLayer(L, 2), lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)));
    return 1;
}

// Picks the chunks for a viewer with `selectChunks(viewer[, {lodDistance}])`.
int Terrain3DBinding::selectChunks(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const auto tiles = std::to_array<TerrainLod3D::Tile>({{.terrain = &terrain, .column = 0, .row = 0}});
    TerrainLod3D lod;
    const std::span<const TerrainLod3D::Chunk> chunks = lod.select(tiles, lua::Stack::read<haylen::math::Vec3>(L, 2), readLodOptions(L, 3));
    pushChunks(L, tiles, chunks);
    return 1;
}

int Terrain3DBinding::newChunkMesh(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    const auto tiles = std::to_array<TerrainLod3D::Tile>({{.terrain = &terrain, .column = 0, .row = 0}});
    pushChunkMesh(L, tiles, readChunk(L, 2, tiles));
    return 1;
}

// Makes the heightfield of the terrain with `newCollisionShape([{backend}])`, with the selected backend unless `backend` names another.
int Terrain3DBinding::newCollisionShape(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {lua::physics3d::Physics3DBinding::kBackendFields});
    }

    const std::shared_ptr<haylen::physics3d::Backend3D> backend = lua::physics3d::Physics3DBinding::readBackend(L, 2);
    const haylen::physics3d::CollisionShape3D::Settings settings{.geometry = terrain.toHeightField()};
    lua::physics3d::CollisionShape3DBinding::push(L, backend->createShape(settings));
    return 1;
}

// Adds the triangles to the geometry of a navigation mesh with `addTo(geometry[, {area}])`.
int Terrain3DBinding::addTo(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    haylen::navigation3d::SourceGeometry3D& geometry = lua::Userdata::check<haylen::navigation3d::SourceGeometry3D>(L, 2);
    std::string area(haylen::navigation3d::SourceGeometry3D::kGround);
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kAreaFields});
        fields.read("area", area);
    }

    terrain.addTo(geometry, area);
    return 0;
}

// Places instances with `scatter({map, spacing, seed, region, minScale, maxScale, maxSlope, alignToNormal})` and returns them in a float buffer, eight floats for each: the position, the rotation as a quaternion and the scale.
int Terrain3DBinding::scatter(lua_State* L) {
    const Terrain3D& terrain = lua::Userdata::check<Terrain3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kScatterFields});
    TerrainScatter3D::Options options;
    lua_Integer seed = 1;
    if (lua_getfield(L, 2, "map") != LUA_TNIL) {
        options.map = readLayer(L, -1);
    }
    lua_pop(L, 1);
    fields.read("spacing", options.spacing);
    fields.read("seed", seed);
    if (lua_getfield(L, 2, "region") != LUA_TNIL) {
        options.region = lua::Stack::read<haylen::math::Box3D>(L, -1);
    }
    lua_pop(L, 1);
    fields.read("minScale", options.minScale);
    fields.read("maxScale", options.maxScale);
    fields.read("maxSlope", options.maxSlope);
    fields.read("alignToNormal", options.alignToNormal);
    options.seed = static_cast<std::uint64_t>(seed);

    std::vector<TerrainScatter3D::Instance> instances;
    TerrainScatter3D::scatter(terrain, options, instances);
    if (instances.size() > haylen::core::FloatBuffer::kMaxSize / kInstanceFloats) {
        throw std::invalid_argument("The scatter placed more instances than a float buffer holds. Scatter a smaller region.");
    }

    auto buffer = std::make_shared<haylen::core::FloatBuffer>(instances.size() * kInstanceFloats);
    const std::span<float> values = buffer->getValues();
    for (std::size_t index = 0; index < instances.size(); ++index) {
        const TerrainScatter3D::Instance& instance = instances[index];
        const std::span<float> item = values.subspan(index * kInstanceFloats, kInstanceFloats);
        item[0] = instance.position.x;
        item[1] = instance.position.y;
        item[2] = instance.position.z;
        item[3] = instance.rotation.x;
        item[4] = instance.rotation.y;
        item[5] = instance.rotation.z;
        item[6] = instance.rotation.w;
        item[7] = instance.scale;
    }

    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

int Terrain3DBinding::resolution(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D>(L, 1).getOptions().resolution);
    return 1;
}

int Terrain3DBinding::size(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Terrain3D>(L, 1).getOptions().size);
    return 1;
}

int Terrain3DBinding::maxHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Terrain3D>(L, 1).getOptions().height);
    return 1;
}

int Terrain3DBinding::setPosition(lua_State* L) {
    lua::Userdata::check<Terrain3D>(L, 1).setPosition(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int Terrain3DBinding::position(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Terrain3D>(L, 1).getOptions().position);
    return 1;
}

int Terrain3DBinding::spacing(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Terrain3D>(L, 1).getSpacing());
    return 1;
}

int Terrain3DBinding::chunkCells(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D>(L, 1).getOptions().chunkCells);
    return 1;
}

int Terrain3DBinding::layers(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D>(L, 1).getOptions().layers);
    return 1;
}

int Terrain3DBinding::densityMaps(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D>(L, 1).getOptions().densityMaps);
    return 1;
}

int Terrain3DBinding::bounds(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Terrain3D>(L, 1).getBounds());
    return 1;
}

int Terrain3DBinding::revision(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D>(L, 1).getRevision());
    return 1;
}

int Terrain3DBinding::holeCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<Terrain3D>(L, 1).getHoleCount()));
    return 1;
}

int Terrain3DBinding::levelCount(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D>(L, 1).getLevelCount());
    return 1;
}

int Terrain3DBinding::editColumn(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D::Edit>(L, 1).column);
    return 1;
}

int Terrain3DBinding::editRow(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D::Edit>(L, 1).row);
    return 1;
}

int Terrain3DBinding::editColumns(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D::Edit>(L, 1).columns);
    return 1;
}

int Terrain3DBinding::editRows(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<Terrain3D::Edit>(L, 1).rows);
    return 1;
}

int Terrain3DBinding::editHeights(lua_State* L) {
    const std::vector<float>& heights = lua::Userdata::check<Terrain3D::Edit>(L, 1).heights;
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(heights.size());
    buffer->set(0, heights);
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

int Terrain3DBinding::editWeights(lua_State* L) {
    pushBytes(L, lua::Userdata::check<Terrain3D::Edit>(L, 1).weights);
    return 1;
}

int Terrain3DBinding::editDensityValues(lua_State* L) {
    pushBytes(L, lua::Userdata::check<Terrain3D::Edit>(L, 1).density);
    return 1;
}

int Terrain3DBinding::editHoles(lua_State* L) {
    pushBytes(L, lua::Userdata::check<Terrain3D::Edit>(L, 1).holes);
    return 1;
}

int Terrain3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newTerrain", &lua::Binding::native<&newTerrain>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    TerrainTiles3DBinding::addFunctions(L);
    TerrainStream3DBinding::addFunctions(L);
    TerrainSurface3DBinding::addFunctions(L);
    Tileset3DBinding::addFunctions(L);
    TileMap3DBinding::addFunctions(L);
    TerrainComponent3DBinding::addFunctions(L);
    return 1;
}

void Terrain3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Terrain3D>(L).function("setHeights", &lua::Binding::native<&setHeights>).function("heights", &lua::Binding::native<&getHeights>).function("setWeights", &lua::Binding::native<&setWeights>).function("weights", &lua::Binding::native<&getWeights>).function("setDensityValues", &lua::Binding::native<&setDensityValues>).function("densityValues", &lua::Binding::native<&getDensityValues>).function("setHoles", &lua::Binding::native<&setHoles>).function("holes", &lua::Binding::native<&getHoles>).function("sample", &lua::Binding::native<&sample>).function("setSample", &lua::Binding::native<&setSample>).function("setHole", &lua::Binding::native<&setHole>).function("isHole", &lua::Binding::native<&isHole>).function("heightAt", &lua::Binding::native<&heightAt>).function("normalAt", &lua::Binding::native<&normalAt>).function("raycast", &lua::Binding::native<&raycast>).function("applyBrush", &lua::Binding::native<&applyBrush>).function("readRegion", &lua::Binding::native<&readRegion>).function("writeRegion", &lua::Binding::native<&writeRegion>).function("undo", &lua::Binding::native<&undo>).function("weight", &lua::Binding::native<&weight>).function("density", &lua::Binding::native<&density>).function("setDensity", &lua::Binding::native<&setDensity>).function("sampleDensity", &lua::Binding::native<&sampleDensity>).function("selectChunks", &lua::Binding::native<&selectChunks>).function("newChunkMesh", &lua::Binding::native<&newChunkMesh>).function("newCollisionShape", &lua::Binding::native<&newCollisionShape>).function("addTo", &lua::Binding::native<&addTo>).function("scatter", &lua::Binding::native<&scatter>).property("resolution", &lua::Binding::native<&resolution>).property("size", &lua::Binding::native<&size>).property("height", &lua::Binding::native<&maxHeight>).property("position", &lua::Binding::native<&position>, &lua::Binding::native<&setPosition>).property("spacing", &lua::Binding::native<&spacing>).property("chunkCells", &lua::Binding::native<&chunkCells>).property("layers", &lua::Binding::native<&layers>).property("densityMaps", &lua::Binding::native<&densityMaps>).property("bounds", &lua::Binding::native<&bounds>).property("revision", &lua::Binding::native<&revision>).property("holeCount", &lua::Binding::native<&holeCount>).property("levelCount", &lua::Binding::native<&levelCount>).install();
    lua::ClassBuilder<Terrain3D::Edit>(L).property("column", &lua::Binding::native<&editColumn>).property("row", &lua::Binding::native<&editRow>).property("columns", &lua::Binding::native<&editColumns>).property("rows", &lua::Binding::native<&editRows>).function("heights", &lua::Binding::native<&editHeights>).function("weights", &lua::Binding::native<&editWeights>).function("densityValues", &lua::Binding::native<&editDensityValues>).function("holes", &lua::Binding::native<&editHoles>).install();
    lua::RegisteredObjects::add<Terrain3D>(L);
    TerrainTiles3DBinding::install(L);
    TerrainStream3DBinding::install(L);
    TerrainSurface3DBinding::install(L);
    Tileset3DBinding::install(L);
    TileMap3DBinding::install(L);
    lua::Binding::preload(L, "haylen.terrain3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::terrain3d
