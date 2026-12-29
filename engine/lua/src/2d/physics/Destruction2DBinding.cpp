#include "2d/physics/Destruction2DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Owner2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/Fracture2D.hpp"
#include "haylen/2d/physics/Terrain2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "math/Polygon2DBinding.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Terrain2D>> {
    static constexpr const char* kName = "haylen.Terrain2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Terrain2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::Terrain2D& Destruction2DBinding::checkTerrain(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::Terrain2D>::check(L, "terrain");
}

haylen::physics2d::Explosion2D::Options Destruction2DBinding::readExplosion(lua_State* L, int index, haylen::physics2d::Explosion2D::Options options) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kExplosionFields});
    fields.read("center", options.center);
    fields.read("radius", options.radius);
    fields.read("impulse", options.impulse);
    fields.read("falloff", options.falloff);
    fields.read("occlusion", options.occlusion);
    if (lua_getfield(L, index, "mask") != LUA_TNIL) {
        options.mask = CollisionShape2DBinding::readCategories(L, -1, "an explosion", "mask");
    }

    lua_pop(L, 1);
    return options;
}

void Destruction2DBinding::pushHits(lua_State* L, int worldIndex, const std::vector<haylen::physics2d::Explosion2D::Hit>& hits) {
    const int world = lua_absindex(L, worldIndex);
    lua_createtable(L, static_cast<int>(hits.size()), 0);
    for (std::size_t index = 0; index < hits.size(); ++index) {
        lua_createtable(L, 0, 3);
        Physics2DBinding::push(L, world, hits[index].body);
        lua_setfield(L, -2, "body");
        lua::Stack::push(L, hits[index].point);
        lua_setfield(L, -2, "point");
        lua::Stack::push(L, hits[index].impulse);
        lua_setfield(L, -2, "impulse");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

// Creates a terrain with `world:addTerrain({columns, rows, cellSize, position, chunkSize, simplifyTolerance, friction, restitution, category, mask, group})`. Its user value is the world object, which its bodies belong to.
int Destruction2DBinding::addTerrain(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    haylen::physics2d::Terrain2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kTerrainFields, CollisionShape2DBinding::kMaterialFields});
        fields.read("columns", options.columns);
        fields.read("rows", options.rows);
        fields.read("cellSize", options.cellSize);
        fields.read("position", options.position);
        fields.read("chunkSize", options.chunkSize);
        fields.read("simplifyTolerance", options.simplifyTolerance);
        options.material = CollisionShape2DBinding::readMaterial(fields, options.material);
        options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, {});
    }

    lua::Userdata::emplace<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Terrain2D>>(L, world, std::make_shared<haylen::physics2d::Terrain2D>(*world, options));
    Owner2DBinding<haylen::physics2d::Terrain2D>::keep(L);
    return 1;
}

// Sets every sample with `terrain.samples = values`, from a list of values from 0 to 1 stored row by row or from a function of the column and row that returns them.
int Destruction2DBinding::terrainSetSamples(lua_State* L) {
    const haylen::physics2d::Terrain2D& terrain = checkTerrain(L);
    const auto columns = static_cast<std::size_t>(terrain.getColumns());
    const bool computed = lua_isfunction(L, 3);
    if (!computed) {
        luaL_checktype(L, 3, LUA_TTABLE);
    }

    const std::size_t count = computed ? columns * static_cast<std::size_t>(terrain.getRows()) : static_cast<std::size_t>(lua_rawlen(L, 3));
    std::vector<std::uint8_t> values(count);
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (computed) {
            lua_pushvalue(L, 3);
            lua_pushinteger(L, static_cast<lua_Integer>(index % columns));
            lua_pushinteger(L, static_cast<lua_Integer>(index / columns));
            lua_call(L, 2, 1);
        } else {
            lua_rawgeti(L, 3, static_cast<lua_Integer>(index + 1));
        }

        const double value = lua::ValueCheck::readNumber(L, -1);
        values[index] = static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255.0));
        lua_pop(L, 1);
    }

    // The function of the samples may have destroyed the terrain.
    checkTerrain(L).setSamples(values);
    return 0;
}

int Destruction2DBinding::terrainSample(lua_State* L) {
    const haylen::physics2d::Terrain2D& terrain = checkTerrain(L);
    lua::Stack::push(L, static_cast<float>(terrain.getSample(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3))) / 255.0F);
    return 1;
}

int Destruction2DBinding::terrainGetSamples(lua_State* L) {
    const std::span<const std::uint8_t> samples = checkTerrain(L).getSamples();
    lua_createtable(L, static_cast<int>(samples.size()), 0);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        lua_pushnumber(L, static_cast<lua_Number>(samples[index]) / 255.0);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Destruction2DBinding::terrainIsSolid(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).isSolid(lua::Stack::read<haylen::math::Vec2>(L, 2)));
    return 1;
}

int Destruction2DBinding::terrainFill(lua_State* L) {
    checkTerrain(L).fill(lua::Stack::read<haylen::math::Circle2D>(L, 2));
    return 0;
}

int Destruction2DBinding::terrainCarve(lua_State* L) {
    checkTerrain(L).carve(lua::Stack::read<haylen::math::Circle2D>(L, 2));
    return 0;
}

int Destruction2DBinding::terrainFillPolygon(lua_State* L) {
    checkTerrain(L).fill(lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2));
    return 0;
}

int Destruction2DBinding::terrainCarvePolygon(lua_State* L) {
    checkTerrain(L).carve(lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2));
    return 0;
}

// Carves a crater with `explode(circle, blast)` and returns the hits of the blast, whose options default to the center of the crater and twice its radius.
int Destruction2DBinding::terrainExplode(lua_State* L) {
    haylen::physics2d::Terrain2D& terrain = checkTerrain(L);
    const auto crater = lua::Stack::read<haylen::math::Circle2D>(L, 2);
    haylen::physics2d::Explosion2D::Options blast{.center = crater.center, .radius = crater.radius * 2.0F};
    if (!lua_isnoneornil(L, 3)) {
        blast = readExplosion(L, 3, blast);
    }

    const std::vector<haylen::physics2d::Explosion2D::Hit> hits = terrain.explode(crater, blast);
    lua_getiuservalue(L, 1, 1);
    pushHits(L, -1, hits);
    return 1;
}

int Destruction2DBinding::terrainUpdate(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).update());
    return 1;
}

int Destruction2DBinding::terrainOutlines(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).getOutlines());
    return 1;
}

int Destruction2DBinding::terrainBodies(lua_State* L) {
    const std::vector<haylen::physics2d::Body2D> bodies = checkTerrain(L).getBodies();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::pushList(L, -1, bodies);
    return 1;
}

int Destruction2DBinding::terrainColumns(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).getColumns());
    return 1;
}

int Destruction2DBinding::terrainRows(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).getRows());
    return 1;
}

int Destruction2DBinding::terrainCellSize(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).getCellSize());
    return 1;
}

int Destruction2DBinding::terrainBounds(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).getBounds());
    return 1;
}

int Destruction2DBinding::terrainChunkCount(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).getChunkCount());
    return 1;
}

int Destruction2DBinding::terrainDirtyChunkCount(lua_State* L) {
    lua::Stack::push(L, checkTerrain(L).getDirtyChunkCount());
    return 1;
}

// Pushes bodies away with `world:explode({center, radius, impulse, falloff, occlusion, mask})` and returns the hits.
int Destruction2DBinding::explode(lua_State* L) {
    haylen::physics2d::PhysicsWorld2D& world = lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, 1);
    pushHits(L, 1, haylen::physics2d::Explosion2D::apply(world, readExplosion(L, 2, {})));
    return 1;
}

// Breaks a body with `fracture(body, {pieces, impact, seed, minPieceArea})` and returns its pieces.
int Destruction2DBinding::fracture(lua_State* L) {
    const haylen::physics2d::Body2D body = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, 1).handle;
    haylen::physics2d::Fracture2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFractureFields});
        fields.read("pieces", options.pieces);
        fields.read("impact", options.impact);
        fields.read("seed", options.seed);
        fields.read("minPieceArea", options.minPieceArea);
    }

    const std::vector<haylen::physics2d::Body2D> pieces = haylen::physics2d::Fracture2D::fracture(body, options);
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::pushList(L, -1, pieces);
    return 1;
}

int Destruction2DBinding::splitPolygon(lua_State* L) {
    haylen::physics2d::Fracture2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFractureFields});
        fields.read("pieces", options.pieces);
        fields.read("impact", options.impact);
        fields.read("seed", options.seed);
        fields.read("minPieceArea", options.minPieceArea);
    }

    lua::Stack::push(L, haylen::physics2d::Fracture2D::splitPolygon(lua::math::Polygon2DBinding::readShape(L, 1), options));
    return 1;
}

void Destruction2DBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Terrain2D>>(L).function("destroy", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Terrain2D>::destroy>).property("valid", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Terrain2D>::isValid>).function("sample", &lua::Binding::native<&terrainSample>).function("isSolid", &lua::Binding::native<&terrainIsSolid>).function("fill", &lua::Binding::native<&terrainFill>).function("carve", &lua::Binding::native<&terrainCarve>).function("fillPolygon", &lua::Binding::native<&terrainFillPolygon>).function("carvePolygon", &lua::Binding::native<&terrainCarvePolygon>).function("explode", &lua::Binding::native<&terrainExplode>).function("update", &lua::Binding::native<&terrainUpdate>).function("outlines", &lua::Binding::native<&terrainOutlines>).function("bodies", &lua::Binding::native<&terrainBodies>).property("samples", &lua::Binding::native<&terrainGetSamples>, &lua::Binding::native<&terrainSetSamples>).property("columns", &lua::Binding::native<&terrainColumns>).property("rows", &lua::Binding::native<&terrainRows>).property("cellSize", &lua::Binding::native<&terrainCellSize>).property("bounds", &lua::Binding::native<&terrainBounds>).property("chunkCount", &lua::Binding::native<&terrainChunkCount>).property("dirtyChunkCount", &lua::Binding::native<&terrainDirtyChunkCount>).install();
}

void Destruction2DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"fracture", &lua::Binding::native<&fracture>},
        {"splitPolygon", &lua::Binding::native<&splitPolygon>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::physics2d
