#include "2d/graphics/Filter2DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>

#include "2d/graphics/BlurMap2DBinding.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics2d {

using haylen::graphics2d::Filter2D;

// A table with keys besides the items of its list, such as `{blur = 4}` without the braces of the list, is no list of functions.
Filter2D Filter2DBinding::read(lua_State* L, std::string_view field) {
    if (!lua_istable(L, -1) || countKeys(L) != lua_rawlen(L, -1)) {
        throw std::invalid_argument(std::format("The option \"{}\" takes a list of filter functions, such as {{{{blur = 4}}, {{saturate = 0.5}}}}.", field));
    }

    Filter2D filter;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, field, item, LUA_TTABLE);
        const Filter2D::Function function = readFunction(L, field, item);
        lua_pop(L, 1);
        filter.add(function);
    }

    return filter;
}

// The one key of the table names the function, and its value is the amount, the shadow or the matrix of the function.
Filter2D::Function Filter2DBinding::readFunction(lua_State* L, std::string_view field, lua_Integer item) {
    const int table = lua_absindex(L, -1);
    lua_pushnil(L);
    if (lua_next(L, table) == 0 || lua_type(L, -2) != LUA_TSTRING) {
        throw std::invalid_argument(std::format("Item {} of the option \"{}\" must name one filter function, such as {{blur = 4}}.", item, field));
    }

    const std::string name = lua_tostring(L, -2);
    const std::optional<Filter2D::Kind> kind = haylen::core::EnumNames<Filter2D::Kind>::fromName(name);
    if (!kind) {
        throw std::invalid_argument(std::format("Item {} of the option \"{}\" names the unknown filter function \"{}\". Use \"blur\", \"brightness\", \"contrast\", \"saturate\", \"grayscale\", \"hueRotate\", \"invert\", \"sepia\", \"dropShadow\" or \"colorMatrix\".", item, field, name));
    }

    Filter2D::Function function{.kind = *kind};
    if (*kind == Filter2D::Kind::DropShadow) {
        readShadow(L, function.shadow);
    } else if (*kind == Filter2D::Kind::ColorMatrix) {
        readMatrix(L, function.matrix);
    } else if (*kind == Filter2D::Kind::Blur) {
        BlurMap2DBinding::read(L, name, function.amount, function.map);
    } else {
        lua::Table::readValue(L, name, function.amount);
    }

    lua_pop(L, 1);
    if (lua_next(L, table) != 0) {
        throw std::invalid_argument(std::format("Item {} of the option \"{}\" must name one filter function, and it names more.", item, field));
    }

    return function;
}

std::size_t Filter2DBinding::countKeys(lua_State* L) {
    const int table = lua_absindex(L, -1);
    std::size_t count = 0;
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        lua_pop(L, 1);
        ++count;
    }

    return count;
}

void Filter2DBinding::readShadow(lua_State* L, Filter2D::DropShadow& shadow) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The filter function \"dropShadow\" takes a table, such as {y = 4, blur = 8, color = '#66000000'}.");
    }

    // clang-format off
    lua::Table::readFields(L, -1, kShadowFields, {}, [L, &shadow](std::string_view key) {
        if (key == "x") {
            lua::Table::readValue(L, key, shadow.offset.x);
        } else if (key == "y") {
            lua::Table::readValue(L, key, shadow.offset.y);
        } else if (key == "blur") {
            lua::Table::readValue(L, key, shadow.blur);
        } else if (key == "color") {
            lua::Table::readValue(L, key, shadow.color);
        }
    });
    // clang-format on
}

void Filter2DBinding::readMatrix(lua_State* L, Filter2D::ColorMatrix& matrix) {
    if (!lua_istable(L, -1) || lua_rawlen(L, -1) != matrix.values.size()) {
        throw std::invalid_argument("The filter function \"colorMatrix\" takes a list of 20 numbers, four rows of five for the red, green, blue and alpha of the result.");
    }

    for (std::size_t index = 0; index < matrix.values.size(); ++index) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(index + 1));
        lua::Table::readValue(L, "colorMatrix", matrix.values[index]);
        lua_pop(L, 1);
    }
}

} // namespace haylen::lua::graphics2d
