#include "2d/graphics/Glass2DBinding.hpp"

#include <lua.hpp>

#include <stdexcept>

#include "2d/graphics/BlurMap2DBinding.hpp"
#include "2d/graphics/Filter2DBinding.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics2d {

int Glass2DBinding::drawGlass(lua_State* L) {
    haylen::graphics2d::Shape2D shape{.bounds = lua::Stack::read<haylen::math::Rect2D>(L, 1)};
    haylen::graphics2d::Glass2D glass;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 2, kGlassFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &shape, &glass](std::string_view key) {
            readGlassField(L, key, glass);
            lua::TypeConverter2D::readShapeField(L, key, shape);
        });
        // clang-format on

        // The filter reads after every other option, so its blur takes the place of the blur whatever the order of the keys.
        if (lua_getfield(L, 2, "filter") != LUA_TNIL) {
            const haylen::graphics2d::Filter2D filter = Filter2DBinding::read(L, "filter");
            if (filter.dropShadow) {
                throw std::invalid_argument("The option \"filter\" of a glass takes no drop shadow, since a glass shows what lies behind it.");
            }

            glass.colors = filter.colors;
            if (filter.blur > 0.0F || filter.blurMap) {
                glass.blur = filter.blur;
                glass.blurMap = filter.blurMap;
            }
        }

        lua_pop(L, 1);
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawGlass(shape, glass, lua::TypeConverter2D::readDrawOrder(L, 2, {kGlassFields}));
    return 0;
}

void Glass2DBinding::readGlassField(lua_State* L, std::string_view key, haylen::graphics2d::Glass2D& glass) {
    if (key == "blur") {
        BlurMap2DBinding::read(L, key, glass.blur, glass.blurMap);
    } else if (key == "saturation") {
        lua::Table::readValue(L, key, glass.saturation);
    } else if (key == "brightness") {
        lua::Table::readValue(L, key, glass.brightness);
    } else if (key == "tint") {
        lua::Table::readValue(L, key, glass.tint);
    } else if (key == "rim") {
        lua::Table::readValue(L, key, glass.rim);
    } else if (key == "rimWidth") {
        lua::Table::readValue(L, key, glass.rimWidth);
    } else if (key == "refraction") {
        lua::Table::readValue(L, key, glass.refraction);
    }
}

} // namespace haylen::lua::graphics2d
