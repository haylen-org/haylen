#include "3d/navigation/NavigationOptions3D.hpp"

#include <lua.hpp>
#include <optional>

#include <cstdint>
#include <stdexcept>
#include <utility>

#include "3d/navigation/NavQueryFilter3DBinding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::navigation3d {

haylen::navigation3d::NavMeshSettings3D NavigationOptions3D::readSettings(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::navigation3d::NavMeshSettings3D settings;
    if (lua_isnoneornil(L, index)) {
        return settings;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kSettingFields, kBoundsField, extra});
    fields.read("cellSize", settings.cellSize);
    fields.read("cellHeight", settings.cellHeight);
    fields.read("agentHeight", settings.agentHeight);
    fields.read("agentRadius", settings.agentRadius);
    fields.read("agentMaxClimb", settings.agentMaxClimb);
    fields.read("agentMaxSlope", settings.agentMaxSlope);
    fields.read("regionMinArea", settings.regionMinArea);
    fields.read("regionMergeArea", settings.regionMergeArea);
    fields.read("edgeMaxLength", settings.edgeMaxLength);
    fields.read("edgeMaxError", settings.edgeMaxError);
    fields.read("polygonMaxVertices", settings.polygonMaxVertices);
    fields.read("detailSampleDistance", settings.detailSampleDistance);
    fields.read("detailSampleMaxError", settings.detailSampleMaxError);
    fields.read("partition", settings.partition);
    fields.read("tileSize", settings.tileSize);
    fields.read("filterLowObstacles", settings.filterLowObstacles);
    fields.read("filterLedges", settings.filterLedges);
    fields.read("filterLowCeilings", settings.filterLowCeilings);
    fields.read("obstacles", settings.obstacles);
    fields.read("maxObstacles", settings.maxObstacles);

    lua_getfield(L, index, "bounds");
    if (!lua_isnil(L, -1)) {
        haylen::math::Box3D bounds;
        lua::Table::readValue(L, "bounds", bounds);
        settings.bounds = bounds;
    }
    lua_pop(L, 1);

    settings.validate();
    return settings;
}

haylen::navigation3d::NavMesh3D::QueryOptions NavigationOptions3D::readQuery(lua_State* L, int index, std::initializer_list<std::span<const std::string_view>> extras) {
    haylen::navigation3d::NavMesh3D::QueryOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kQueryFields, extras, [L, &options](std::string_view key) {
        if (key == "filter") {
            options.filter = &lua::Userdata::check<ScriptedNavQueryFilter3D>(L, -1).filter;
        } else if (key == "searchExtents") {
            lua::Table::readValue(L, key, options.searchExtents);
        } else if (key == "maxNodes") {
            lua::Table::readValue(L, key, options.maxNodes);
        } else if (key == "maxPolygons") {
            lua::Table::readValue(L, key, options.maxPolygons);
        } else {
            lua::Table::readValue(L, key, options.maxPoints);
        }
    });
    // clang-format on

    return options;
}

haylen::math::Random& NavigationOptions3D::readRandom(lua_State* L, int index, haylen::math::Random& own) {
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

haylen::navigation3d::NavLink3D NavigationOptions3D::readLink(lua_State* L, int start, int end, int options) {
    haylen::navigation3d::NavLink3D link{.start = lua::Stack::read<haylen::math::Vec3>(L, start), .end = lua::Stack::read<haylen::math::Vec3>(L, end)};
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

haylen::navigation3d::NavObstacle3D NavigationOptions3D::readObstacle(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kObstacleFields});
    haylen::navigation3d::NavObstacle3D obstacle;
    fields.read("shape", obstacle.shape);
    fields.read("position", obstacle.position);
    fields.read("radius", obstacle.radius);
    fields.read("height", obstacle.height);
    fields.read("halfExtents", obstacle.halfExtents);
    fields.read("yaw", obstacle.yaw);
    return obstacle;
}

haylen::navigation3d::Crowd3D::Options NavigationOptions3D::readCrowd(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::navigation3d::Crowd3D::Options options;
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

haylen::navigation3d::NavVolume3D::Settings NavigationOptions3D::readVolumeSettings(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::navigation3d::NavVolume3D::Settings settings;
    if (lua_isnoneornil(L, index)) {
        return settings;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kVolumeSettingFields, extra});
    fields.read("cellSize", settings.cellSize);
    fields.read("agentRadius", settings.agentRadius);
    lua_getfield(L, index, "bounds");
    if (!lua_isnil(L, -1)) {
        haylen::math::Box3D bounds;
        lua::Table::readValue(L, "bounds", bounds);
        settings.bounds = bounds;
    }
    lua_pop(L, 1);

    settings.validate();
    return settings;
}

haylen::navigation3d::NavVolume3D::QueryOptions NavigationOptions3D::readVolumeQuery(lua_State* L, int index, std::initializer_list<std::span<const std::string_view>> extras) {
    haylen::navigation3d::NavVolume3D::QueryOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kVolumeQueryFields, extras, [L, &options](std::string_view key) {
        if (key == "filter") {
            options.filter = &lua::Userdata::check<ScriptedNavQueryFilter3D>(L, -1).filter;
        } else if (key == "searchExtents") {
            lua::Table::readValue(L, key, options.searchExtents);
        } else if (key == "maxNodes") {
            lua::Table::readValue(L, key, options.maxNodes);
        } else {
            lua::Table::readValue(L, key, options.smooth);
        }
    });
    // clang-format on

    options.validate();
    return options;
}

void NavigationOptions3D::pushVolumeSettings(lua_State* L, const haylen::navigation3d::NavVolume3D::Settings& settings) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, settings.cellSize);
    lua_setfield(L, -2, "cellSize");
    lua::Stack::push(L, settings.agentRadius);
    lua_setfield(L, -2, "agentRadius");
    if (settings.bounds) {
        lua::Stack::push(L, *settings.bounds);
        lua_setfield(L, -2, "bounds");
    }
}

void NavigationOptions3D::pushAreaName(lua_State* L, const haylen::navigation3d::NavMesh3D& mesh, std::uint8_t area) {
    if (area == 0 || area > mesh.getAreas().size()) {
        lua::Stack::push(L, std::string_view("none"));
        return;
    }

    lua::Stack::push(L, std::string_view(mesh.getAreas()[area - 1U]));
}

void NavigationOptions3D::pushLocation(lua_State* L, const haylen::navigation3d::NavMesh3D& mesh, const std::optional<haylen::navigation3d::NavMesh3D::Location>& location) {
    if (!location) {
        lua_pushnil(L);
        return;
    }

    lua_createtable(L, 0, 3);
    lua::Stack::push(L, location->position);
    lua_setfield(L, -2, "position");
    lua_pushinteger(L, static_cast<lua_Integer>(location->polygon));
    lua_setfield(L, -2, "polygon");
    pushAreaName(L, mesh, location->area);
    lua_setfield(L, -2, "area");
}

void NavigationOptions3D::pushLink(lua_State* L, const haylen::navigation3d::NavLink3D& link) {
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

void NavigationOptions3D::pushObstacle(lua_State* L, const haylen::navigation3d::NavObstacle3D& obstacle) {
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, obstacle.shape);
    lua_setfield(L, -2, "shape");
    lua::Stack::push(L, obstacle.position);
    lua_setfield(L, -2, "position");
    if (obstacle.shape == haylen::navigation3d::NavObstacle3D::Shape::Cylinder) {
        lua::Stack::push(L, obstacle.radius);
        lua_setfield(L, -2, "radius");
        lua::Stack::push(L, obstacle.height);
        lua_setfield(L, -2, "height");
        return;
    }

    lua::Stack::push(L, obstacle.halfExtents);
    lua_setfield(L, -2, "halfExtents");
    lua::Stack::push(L, obstacle.yaw);
    lua_setfield(L, -2, "yaw");
}

void NavigationOptions3D::pushSettings(lua_State* L, const haylen::navigation3d::NavMeshSettings3D& settings) {
    lua_createtable(L, 0, 21);
    const std::array<std::pair<const char*, float>, 13> numbers{{{"cellSize", settings.cellSize}, {"cellHeight", settings.cellHeight}, {"agentHeight", settings.agentHeight}, {"agentRadius", settings.agentRadius}, {"agentMaxClimb", settings.agentMaxClimb}, {"agentMaxSlope", settings.agentMaxSlope}, {"regionMinArea", settings.regionMinArea}, {"regionMergeArea", settings.regionMergeArea}, {"edgeMaxLength", settings.edgeMaxLength}, {"edgeMaxError", settings.edgeMaxError}, {"detailSampleDistance", settings.detailSampleDistance}, {"detailSampleMaxError", settings.detailSampleMaxError}, {"tileSize", settings.tileSize}}};
    for (const auto& [name, value] : numbers) {
        lua::Stack::push(L, value);
        lua_setfield(L, -2, name);
    }

    lua_pushinteger(L, static_cast<lua_Integer>(settings.polygonMaxVertices));
    lua_setfield(L, -2, "polygonMaxVertices");
    lua_pushinteger(L, static_cast<lua_Integer>(settings.maxObstacles));
    lua_setfield(L, -2, "maxObstacles");
    lua::Stack::push(L, settings.partition);
    lua_setfield(L, -2, "partition");
    lua::Stack::push(L, settings.filterLowObstacles);
    lua_setfield(L, -2, "filterLowObstacles");
    lua::Stack::push(L, settings.filterLedges);
    lua_setfield(L, -2, "filterLedges");
    lua::Stack::push(L, settings.filterLowCeilings);
    lua_setfield(L, -2, "filterLowCeilings");
    lua::Stack::push(L, settings.obstacles);
    lua_setfield(L, -2, "obstacles");
    if (settings.bounds) {
        lua::Stack::push(L, *settings.bounds);
        lua_setfield(L, -2, "bounds");
    }
}

} // namespace haylen::lua::navigation3d
