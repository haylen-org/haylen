#include "text/ColorRunReader.hpp"

#include <lua.hpp>

#include <cstddef>
#include <stdexcept>

#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::text {

void ColorRunReader::read(lua_State* L, int index, std::vector<haylen::text::ColorRun>& colors) {
    colors.clear();
    if (lua_type(L, index) != LUA_TTABLE) {
        return;
    }

    lua_getfield(L, index, "colors");
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return;
    }

    if (lua_type(L, -1) != LUA_TTABLE) {
        throw std::invalid_argument("The option \"colors\" of a text is a list of ranges such as \"{from = 0, to = 5, color = '#FFC8861E'}\".");
    }

    const auto count = static_cast<std::size_t>(lua_rawlen(L, -1));
    colors.resize(count);
    for (std::size_t item = 0; item < count; ++item) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(item + 1));
        if (lua_type(L, -1) != LUA_TTABLE) {
            throw std::invalid_argument("Every range of the option \"colors\" of a text is a table such as \"{from = 0, to = 5, color = '#FFC8861E'}\".");
        }

        haylen::text::ColorRun& run = colors[item];
        // clang-format off
        lua::Table::readFields(L, -1, kRunFields, {}, [L, &run](std::string_view key) {
            if (key == "from") {
                lua::Table::readValue(L, key, run.begin);
            } else if (key == "to") {
                lua::Table::readValue(L, key, run.end);
            } else {
                lua::Table::readValue(L, key, run.color);
            }
        });
        // clang-format on
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

} // namespace haylen::lua::text
