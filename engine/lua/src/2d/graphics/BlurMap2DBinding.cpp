#include "2d/graphics/BlurMap2DBinding.hpp"

#include <lua.hpp>

#include <cmath>
#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics2d {

using haylen::graphics2d::BlurMap2D;

void BlurMap2DBinding::read(lua_State* L, std::string_view field, float& radius, std::optional<BlurMap2D>& map) {
    if (!lua_istable(L, -1)) {
        lua::Table::readValue(L, field, radius);
        map.reset();
        return;
    }

    BlurMap2D& read = map.emplace();
    // clang-format off
    lua::Table::readFields(L, -1, kFields, {}, [L, &read](std::string_view key) {
        readField(L, key, read);
    });
    // clang-format on
    read.check();
    if (read.kind == BlurMap2D::Kind::Map && !read.image.isValid()) {
        throw std::invalid_argument(std::format("The option \"{}\" of the kind \"map\" needs a texture in \"image\".", field));
    }

    radius = 0.0F;
}

void BlurMap2DBinding::readField(lua_State* L, std::string_view key, BlurMap2D& map) {
    if (key == "kind") {
        lua::Table::readValue(L, key, map.kind);
    } else if (key == "edge") {
        lua::Table::readValue(L, key, map.edge);
    } else if (key == "from") {
        lua::Table::readValue(L, key, map.from);
    } else if (key == "to") {
        lua::Table::readValue(L, key, map.to);
    } else if (key == "center") {
        lua::Table::readValue(L, key, map.center);
    } else if (key == "reach" && lua_type(L, -1) == LUA_TNUMBER) {
        const auto reach = static_cast<float>(lua_tonumber(L, -1));
        map.reach = {reach, reach};
    } else if (key == "reach") {
        lua::Table::readValue(L, key, map.reach);
    } else if (key == "stops") {
        readStops(L, map);
    } else if (key == "image") {
        lua::Table::readValue(L, key, map.image);
    } else {
        lua::Table::readValue(L, key, map.area.emplace());
    }
}

// The stops read into the fixed room of the map, so a blur that a script gives every frame allocates nothing.
void BlurMap2DBinding::readStops(lua_State* L, BlurMap2D& map) {
    constexpr const char* kProblem = "The stops of a blur are a list of offset and radius pairs, such as {{0, 24}, {1, 0}}.";
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(kProblem);
    }

    const auto count = static_cast<std::size_t>(lua_rawlen(L, -1));
    if (count == 0 || count > BlurMap2D::kMaxStops) {
        throw std::invalid_argument(std::format("The option \"stops\" of a blur takes from 1 to {} stops.", BlurMap2D::kMaxStops));
    }

    for (std::size_t index = 0; index < count; ++index) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(index) + 1);
        if (!lua_istable(L, -1) || lua_rawlen(L, -1) != 2) {
            throw std::invalid_argument(kProblem);
        }

        lua_rawgeti(L, -1, 1);
        lua::Table::readValue(L, "stops", map.stops[index].offset);
        lua_rawgeti(L, -2, 2);
        lua::Table::readValue(L, "stops", map.stops[index].radius);
        lua_pop(L, 3);
    }

    map.stopCount = count;
}

void BlurMap2DBinding::push(lua_State* L, float radius, const std::optional<BlurMap2D>& map) {
    if (!map) {
        lua::Stack::push(L, radius);
        return;
    }

    lua_createtable(L, 0, static_cast<int>(kFields.size()));
    lua::Stack::push(L, map->kind);
    lua_setfield(L, -2, "kind");
    lua::Stack::push(L, map->edge);
    lua_setfield(L, -2, "edge");
    lua::Stack::push(L, map->from);
    lua_setfield(L, -2, "from");
    lua::Stack::push(L, map->to);
    lua_setfield(L, -2, "to");
    lua::Stack::push(L, map->center);
    lua_setfield(L, -2, "center");
    lua::Stack::push(L, map->reach);
    lua_setfield(L, -2, "reach");
    pushStops(L, radius, *map);
    lua_setfield(L, -2, "stops");

    if (map->image.isValid()) {
        lua::Stack::push(L, map->image);
        lua_setfield(L, -2, "image");
    }

    if (map->area) {
        lua::Stack::push(L, *map->area);
        lua_setfield(L, -2, "area");
    }
}

void BlurMap2DBinding::pushStops(lua_State* L, float radius, const BlurMap2D& map) {
    lua_createtable(L, static_cast<int>(map.stopCount), 0);
    lua_Integer place = 0;
    for (const BlurMap2D::Stop& stop : std::span(map.stops).first(map.stopCount)) {
        lua_createtable(L, 2, 0);
        lua::Stack::push(L, stop.offset);
        lua_rawseti(L, -2, 1);
        lua::Stack::push(L, std::hypot(stop.radius, radius));
        lua_rawseti(L, -2, 2);
        lua_rawseti(L, -2, ++place);
    }
}

} // namespace haylen::lua::graphics2d
