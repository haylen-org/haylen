#include "2d/graphics/Box2DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <stdexcept>

#include "graphics/ImageBinding.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::lua::graphics2d {

using haylen::graphics2d::Box2D;

int Box2DBinding::drawBox(lua_State* L) {
    const haylen::math::Rect2D rect = lua::Stack::read<haylen::math::Rect2D>(L, 1);
    reset(scratch);
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 2, kBoxFields, {lua::TypeConverter2D::kDrawOrderFields}, [L](std::string_view key) {
            if (key == "background") {
                readBackground(L, scratch.background);
            } else if (key == "border") {
                readBorder(L, scratch.border);
            } else if (key == "radius") {
                readRadius(L, scratch.corners);
            } else if (key == "cornerShape") {
                readCornerShape(L, scratch.corners);
            } else if (key == "polygon") {
                scratch.polygon = lua::TypeConverter2D::readPolygon(L);
            } else if (key == "shadows") {
                readShadows(L, scratch.shadows);
            } else if (key == "outline") {
                readOutline(L, scratch.outline);
            }
        });
        // clang-format on
    }

    haylen::graphics2d::Renderer2D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
    renderer.drawBox(rect, scratch, lua::TypeConverter2D::readDrawOrder(L, 2, {kBoxFields}));
    scratch.polygon.reset();
    return 0;
}

void Box2DBinding::reset(Box2D& box) noexcept {
    box.background.color = haylen::math::Color::transparent();
    box.background.gradient.reset();
    box.polygon.reset();
    box.border.sides = {};
    box.border.gradient.reset();
    box.border.style = Box2D::BorderStyle::Solid;
    box.border.align = Box2D::BorderAlign::Inside;
    box.border.dash = 0.0F;
    box.border.gap = 0.0F;
    box.corners = {};
    box.shadows.clear();
    box.outline = {};
}

bool Box2DBinding::isGradient(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        return false;
    }

    const int table = lua_absindex(L, index);
    lua_getfield(L, table, "stops");
    lua_getfield(L, table, "colors");
    const bool gradient = !lua_isnil(L, -2) || !lua_isnil(L, -1);
    lua_pop(L, 2);
    return gradient;
}

// A background is a color, or a gradient table of `graphics.Image:fillGradient` laid over the rectangle of the box.
void Box2DBinding::readBackground(lua_State* L, Box2D::Paint& paint) {
    if (isGradient(L, -1)) {
        paint.gradient = lua::graphics::ImageBinding::readGradient(L, lua_absindex(L, -1));
        return;
    }

    lua::Table::readValue(L, "background", paint.color);
}

// The width and the color of the border reach every side, and a side that the table names takes their place with its own.
void Box2DBinding::readBorder(lua_State* L, Box2D::Border& border) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The option \"border\" of a box takes a table, such as {width = 2, color = '#FF202020'}.");
    }

    const int table = lua_absindex(L, -1);
    float width = 0.0F;
    haylen::math::Color color = haylen::math::Color::black();
    // clang-format off
    lua::Table::readFields(L, table, kBorderFields, {}, [L, &border, &width, &color](std::string_view key) {
        if (key == "width") {
            lua::Table::readValue(L, key, width);
        } else if (key == "color" && isGradient(L, -1)) {
            border.gradient = lua::graphics::ImageBinding::readGradient(L, lua_absindex(L, -1));
        } else if (key == "color") {
            lua::Table::readValue(L, key, color);
        } else if (key == "style") {
            lua::Table::readValue(L, key, border.style);
        } else if (key == "align") {
            lua::Table::readValue(L, key, border.align);
        } else if (key == "dash") {
            lua::Table::readValue(L, key, border.dash);
        } else if (key == "gap") {
            lua::Table::readValue(L, key, border.gap);
        }
    });
    // clang-format on

    for (Box2D::Side& side : border.sides) {
        side = {.width = width, .color = color};
    }

    for (std::size_t index = 0; index < kSideKeys.size(); ++index) {
        lua_getfield(L, table, kSideKeys[index].data());
        if (!lua_isnil(L, -1)) {
            readSide(L, kSideKeys[index], border.sides[index]);
        }

        lua_pop(L, 1);
    }
}

// A side is its width alone, which keeps the color of the border, or a table with its width and its color.
void Box2DBinding::readSide(lua_State* L, std::string_view name, Box2D::Side& side) {
    if (lua_type(L, -1) == LUA_TNUMBER) {
        lua::Table::readValue(L, name, side.width);
        return;
    }

    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(std::format("The side \"{}\" of the border of a box takes a width or a table, such as {{width = 2, color = '#FFFF0000'}}.", name));
    }

    // clang-format off
    lua::Table::readFields(L, -1, kSideFields, {}, [L, &side](std::string_view key) {
        if (key == "width") {
            lua::Table::readValue(L, key, side.width);
        } else if (key == "color") {
            lua::Table::readValue(L, key, side.color);
        }
    });
    // clang-format on
}

// The radius is one number for both axes of every corner, a pair of horizontal and vertical radii for every corner, or four corners from the top-left one clockwise, each a number or a pair.
void Box2DBinding::readRadius(lua_State* L, std::array<Box2D::Corner, 4>& corners) {
    if (lua_type(L, -1) == LUA_TNUMBER || (lua_istable(L, -1) && lua_rawlen(L, -1) == 2)) {
        readCornerRadius(L, corners[0]);
        for (Box2D::Corner& corner : corners) {
            corner.radius = corners[0].radius;
        }

        return;
    }

    if (!lua_istable(L, -1) || lua_rawlen(L, -1) != corners.size()) {
        throw std::invalid_argument("The option \"radius\" of a box takes one radius for every corner, a pair {x, y} for every corner or four corners from the top-left one clockwise, each a radius or a pair.");
    }

    for (std::size_t index = 0; index < corners.size(); ++index) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(index + 1));
        readCornerRadius(L, corners[index]);
        lua_pop(L, 1);
    }
}

void Box2DBinding::readCornerRadius(lua_State* L, Box2D::Corner& corner) {
    if (lua_type(L, -1) == LUA_TNUMBER) {
        float radius = 0.0F;
        lua::Table::readValue(L, "radius", radius);
        corner.radius = {radius, radius};
        return;
    }

    if (!lua_istable(L, -1) || lua_rawlen(L, -1) != 2) {
        throw std::invalid_argument("A corner of the option \"radius\" of a box takes a radius or a pair {x, y} of a horizontal and a vertical radius.");
    }

    lua_rawgeti(L, -1, 1);
    lua::Table::readValue(L, "radius", corner.radius.x);
    lua_rawgeti(L, -2, 2);
    lua::Table::readValue(L, "radius", corner.radius.y);
    lua_pop(L, 2);
}

// The shape of the corners is one for every corner or four from the top-left one clockwise.
void Box2DBinding::readCornerShape(lua_State* L, std::array<Box2D::Corner, 4>& corners) {
    if (!lua_istable(L, -1)) {
        readCornerShapeValue(L, corners[0]);
        for (Box2D::Corner& corner : corners) {
            corner.shape = corners[0].shape;
            corner.exponent = corners[0].exponent;
        }

        return;
    }

    if (lua_rawlen(L, -1) != corners.size()) {
        throw std::invalid_argument("The option \"cornerShape\" of a box takes one shape for every corner or four from the top-left one clockwise.");
    }

    for (std::size_t index = 0; index < corners.size(); ++index) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(index + 1));
        readCornerShapeValue(L, corners[index]);
        lua_pop(L, 1);
    }
}

// A shape is the name of one, or the exponent of a superellipse.
void Box2DBinding::readCornerShapeValue(lua_State* L, Box2D::Corner& corner) {
    if (lua_type(L, -1) == LUA_TNUMBER) {
        corner.shape = Box2D::CornerShape::Superellipse;
        lua::Table::readValue(L, "cornerShape", corner.exponent);
        return;
    }

    lua::Table::readValue(L, "cornerShape", corner.shape);
}

void Box2DBinding::readShadows(lua_State* L, std::vector<Box2D::Shadow>& shadows) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The option \"shadows\" of a box takes a list of shadows, such as {{y = 4, blur = 12, color = '#40000000'}}.");
    }

    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "shadows", item, LUA_TTABLE);
        Box2D::Shadow& shadow = shadows.emplace_back();
        // clang-format off
        lua::Table::readFields(L, -1, kShadowFields, {}, [L, &shadow](std::string_view key) {
            if (key == "x") {
                lua::Table::readValue(L, key, shadow.offset.x);
            } else if (key == "y") {
                lua::Table::readValue(L, key, shadow.offset.y);
            } else if (key == "blur") {
                lua::Table::readValue(L, key, shadow.blur);
            } else if (key == "spread") {
                lua::Table::readValue(L, key, shadow.spread);
            } else if (key == "color") {
                lua::Table::readValue(L, key, shadow.color);
            } else if (key == "inset") {
                lua::Table::readValue(L, key, shadow.inset);
            }
        });
        // clang-format on
        lua_pop(L, 1);
    }
}

void Box2DBinding::readOutline(lua_State* L, Box2D::Outline& outline) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The option \"outline\" of a box takes a table, such as {width = 2, color = '#FF3080FF', offset = 2}.");
    }

    // clang-format off
    lua::Table::readFields(L, -1, kOutlineFields, {}, [L, &outline](std::string_view key) {
        if (key == "width") {
            lua::Table::readValue(L, key, outline.width);
        } else if (key == "color") {
            lua::Table::readValue(L, key, outline.color);
        } else if (key == "style") {
            lua::Table::readValue(L, key, outline.style);
        } else if (key == "offset") {
            lua::Table::readValue(L, key, outline.offset);
        } else if (key == "dash") {
            lua::Table::readValue(L, key, outline.dash);
        } else if (key == "gap") {
            lua::Table::readValue(L, key, outline.gap);
        }
    });
    // clang-format on
}

} // namespace haylen::lua::graphics2d
