#include "2d/navigation/NavigationOptions2D.hpp"

#include <lua.hpp>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/navigation/NavQueryFilter2DBinding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::navigation2d {

haylen::navigation2d::NavMeshSettings2D NavigationOptions2D::readSettings(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::navigation2d::NavMeshSettings2D settings;
    if (lua_isnoneornil(L, index)) {
        return settings;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kSettingFields, extra});
    fields.read("tileSize", settings.tileSize);
    fields.read("maxObstacles", settings.maxObstacles);

    lua_getfield(L, index, "bounds");
    if (!lua_isnil(L, -1)) {
        haylen::math::Rect2D bounds;
        lua::Table::readValue(L, "bounds", bounds);
        settings.bounds = bounds;
    }
    lua_pop(L, 1);

    settings.validate();
    return settings;
}

haylen::navigation2d::NavMesh2D::QueryOptions NavigationOptions2D::readQuery(lua_State* L, int index, std::initializer_list<std::span<const std::string_view>> extras) {
    haylen::navigation2d::NavMesh2D::QueryOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kQueryFields, extras, [L, &options](std::string_view key) {
        if (key == "filter") {
            options.filter = &lua::Userdata::check<ScriptedNavQueryFilter2D>(L, -1).filter;
        } else if (key == "searchExtents") {
            lua::Table::readValue(L, key, options.searchExtents);
        } else if (key == "maxNodes") {
            lua::Table::readValue(L, key, options.maxNodes);
        } else if (key == "maxPolygons") {
            lua::Table::readValue(L, key, options.maxPolygons);
        } else if (key == "maxPoints") {
            lua::Table::readValue(L, key, options.maxPoints);
        } else {
            lua::Table::readValue(L, key, options.radius);
        }
    });
    // clang-format on

    if (!options.searchExtents.isFinite() || options.searchExtents.x < 0.0F || options.searchExtents.y < 0.0F) {
        throw std::invalid_argument("The option \"searchExtents\" of a query of a navigation mesh must be a vector of finite numbers of at least zero.");
    }

    return options;
}

haylen::math::Random& NavigationOptions2D::readRandom(lua_State* L, int index, haylen::math::Random& own) {
    haylen::math::Random* random = nullptr;
    std::optional<lua_Integer> seed;
    if (!lua_isnoneornil(L, index)) {
        // clang-format off
        lua::Table::readFields(L, index, kRandomFields, {kQueryFields}, [L, &random, &seed](std::string_view key) {
            if (key == "random") {
                random = &lua::Userdata::check<haylen::math::Random>(L, -1);
            } else {
                lua::Table::readValue(L, key, seed.emplace());
            }
        });
        // clang-format on
    }

    if (random != nullptr) {
        return *random;
    }

    own = seed ? haylen::math::Random(static_cast<std::uint64_t>(*seed)) : haylen::math::Random::fromEntropy();
    return own;
}

haylen::navigation2d::NavLink2D NavigationOptions2D::readLink(lua_State* L, int start, int end, int options) {
    haylen::navigation2d::NavLink2D link{.start = lua::Stack::read<haylen::math::Vec2>(L, start), .end = lua::Stack::read<haylen::math::Vec2>(L, end)};
    if (lua_isnoneornil(L, options)) {
        return link;
    }

    luaL_checktype(L, options, LUA_TTABLE);
    const lua::Options fields(L, options, {kLinkFields});
    fields.read("radius", link.radius);
    fields.read("bidirectional", link.bidirectional);
    fields.read("kind", link.kind);
    fields.read("area", link.area);
    return link;
}

haylen::navigation2d::NavObstacle2D NavigationOptions2D::readObstacle(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kObstacleFields});
    haylen::navigation2d::NavObstacle2D obstacle;
    fields.read("shape", obstacle.shape);
    fields.read("position", obstacle.position);
    fields.read("radius", obstacle.radius);
    fields.read("halfExtents", obstacle.halfExtents);
    fields.read("rotation", obstacle.rotation);
    fields.read("points", obstacle.points);
    return obstacle;
}

haylen::navigation2d::Crowd2D::Options NavigationOptions2D::readCrowd(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::navigation2d::Crowd2D::Options options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kCrowdFields, extra});
    fields.read("maxAgents", options.maxAgents);
    fields.read("maxAgentRadius", options.maxAgentRadius);
    fields.read("pathBudget", options.pathBudget);
    return options;
}

void NavigationOptions2D::pushAreaName(lua_State* L, const std::vector<std::string>& areas, std::uint8_t area) {
    if (area == 0 || area > areas.size()) {
        lua::Stack::push(L, std::string_view("none"));
        return;
    }

    lua::Stack::push(L, std::string_view(areas[area - 1U]));
}

void NavigationOptions2D::pushLocation(lua_State* L, const haylen::navigation2d::NavMesh2D& mesh, const std::optional<haylen::navigation2d::NavMesh2D::Location>& location) {
    if (!location) {
        lua_pushnil(L);
        return;
    }

    lua_createtable(L, 0, 3);
    lua::Stack::push(L, location->position);
    lua_setfield(L, -2, "position");
    lua_pushinteger(L, static_cast<lua_Integer>(location->polygon));
    lua_setfield(L, -2, "polygon");
    pushAreaName(L, mesh.getAreas(), location->area);
    lua_setfield(L, -2, "area");
}

void NavigationOptions2D::pushLink(lua_State* L, const haylen::navigation2d::NavLink2D& link) {
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, link.start);
    lua_setfield(L, -2, "start");
    lua::Stack::push(L, link.end);
    lua_setfield(L, -2, "end");
    lua::Stack::push(L, link.radius);
    lua_setfield(L, -2, "radius");
    lua::Stack::push(L, link.bidirectional);
    lua_setfield(L, -2, "bidirectional");
    lua::Stack::push(L, link.kind);
    lua_setfield(L, -2, "kind");
    lua::Stack::push(L, std::string_view(link.area));
    lua_setfield(L, -2, "area");
}

void NavigationOptions2D::pushObstacle(lua_State* L, const haylen::navigation2d::NavObstacle2D& obstacle) {
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, obstacle.shape);
    lua_setfield(L, -2, "shape");
    lua::Stack::push(L, obstacle.position);
    lua_setfield(L, -2, "position");
    if (obstacle.shape == haylen::navigation2d::NavObstacle2D::Shape::Circle) {
        lua::Stack::push(L, obstacle.radius);
        lua_setfield(L, -2, "radius");
        return;
    }

    if (obstacle.shape == haylen::navigation2d::NavObstacle2D::Shape::Box) {
        lua::Stack::push(L, obstacle.halfExtents);
        lua_setfield(L, -2, "halfExtents");
    } else {
        lua::Stack::push(L, obstacle.points);
        lua_setfield(L, -2, "points");
    }

    lua::Stack::push(L, obstacle.rotation);
    lua_setfield(L, -2, "rotation");
}

void NavigationOptions2D::pushSettings(lua_State* L, const haylen::navigation2d::NavMeshSettings2D& settings) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, settings.tileSize);
    lua_setfield(L, -2, "tileSize");
    lua_pushinteger(L, static_cast<lua_Integer>(settings.maxObstacles));
    lua_setfield(L, -2, "maxObstacles");
    if (settings.bounds) {
        lua::Stack::push(L, *settings.bounds);
        lua_setfield(L, -2, "bounds");
    }
}

} // namespace haylen::lua::navigation2d
