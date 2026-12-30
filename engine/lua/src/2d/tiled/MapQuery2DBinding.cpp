#include "2d/tiled/MapQuery2DBinding.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "2d/tiled/Tiled2DBinding.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/MapQuery2D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "math/Raycast2DBinding.hpp"

namespace haylen::lua::tiled {

const haylen::tiled::Map2D& MapQuery2DBinding::checkMap(lua_State* L) {
    return lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
}

// Casts a ray over a tile layer with `raycastTiles(layer, from, to[, {accept = fn}])`, where `accept(gid)` tells which tiles the ray hits.
int MapQuery2DBinding::raycastTiles(lua_State* L) {
    const haylen::tiled::Map2D& map = checkMap(L);
    const std::string layer = lua::Stack::read<std::string>(L, 2);
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 3), lua::Stack::read<haylen::math::Vec2>(L, 4));
    haylen::tiled::MapQuery2D::AcceptTile accept;
    const std::optional<lua::Options> options = lua::Options::find(L, 5, {kCastFields});
    if (options && options->push("accept")) {
        lua::Table::requireType(L, "accept", LUA_TFUNCTION);
        const int function = lua_gettop(L);
        // clang-format off
        accept = [L, function](std::uint32_t gid) {
            lua_pushvalue(L, function);
            lua_pushinteger(L, static_cast<lua_Integer>(gid));
            lua_call(L, 1, 1);
            const bool accepted = lua_toboolean(L, -1) != 0;
            lua_pop(L, 1);
            return accepted;
        };
        // clang-format on
    }

    const std::optional<haylen::tiled::MapQuery2D::TileHit> hit = haylen::tiled::MapQuery2D(map).raycastTiles(layer, ray, accept);
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua::math::Raycast2DBinding::pushHit(L, {.point = hit->point, .normal = hit->normal, .distance = hit->distance}, ray.length);
    lua_pushinteger(L, hit->column);
    lua_setfield(L, -2, "column");
    lua_pushinteger(L, hit->row);
    lua_setfield(L, -2, "row");
    lua_pushinteger(L, static_cast<lua_Integer>(hit->gid));
    lua_setfield(L, -2, "gid");
    return 1;
}

// Casts a ray against objects with `raycastObjects(layer, from, to)`, where a `nil` layer means every object layer.
int MapQuery2DBinding::raycastObjects(lua_State* L) {
    const haylen::tiled::Map2D& map = checkMap(L);
    const std::string layer = lua_isnoneornil(L, 2) ? std::string{} : lua::Stack::read<std::string>(L, 2);
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 3), lua::Stack::read<haylen::math::Vec2>(L, 4));
    const std::optional<haylen::tiled::MapQuery2D::ObjectHit> hit = haylen::tiled::MapQuery2D(map).raycastObjects(layer, ray);
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua::math::Raycast2DBinding::pushHit(L, {.point = hit->point, .normal = hit->normal, .distance = hit->distance}, ray.length);
    lua_pushinteger(L, static_cast<lua_Integer>(hit->object->id));
    lua_setfield(L, -2, "id");
    lua::Stack::push(L, hit->object->name);
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, hit->object->type);
    lua_setfield(L, -2, "type");
    return 1;
}

// Lists the closed world outlines of the objects with `objectOutlines([layer])`, ready to become navigation mesh obstacles.
int MapQuery2DBinding::objectOutlines(lua_State* L) {
    const haylen::tiled::Map2D& map = checkMap(L);
    std::vector<std::vector<haylen::math::Vec2>> outlines;
    haylen::tiled::MapQuery2D(map).getOutlines(lua_isnoneornil(L, 2) ? std::string{} : lua::Stack::read<std::string>(L, 2), outlines);
    lua::Stack::push(L, outlines);
    return 1;
}

} // namespace haylen::lua::tiled
