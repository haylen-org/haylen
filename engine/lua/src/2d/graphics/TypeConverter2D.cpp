#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Options.hpp"

#include <array>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua {

void Converter<haylen::graphics2d::PartColors2D>::push(lua_State* L, const haylen::graphics2d::PartColors2D& value) {
    lua_createtable(L, 0, 4);
    Stack::push(L, value.red);
    lua_setfield(L, -2, "red");
    Stack::push(L, value.green);
    lua_setfield(L, -2, "green");
    Stack::push(L, value.blue);
    lua_setfield(L, -2, "blue");
    Stack::push(L, value.yellow);
    lua_setfield(L, -2, "yellow");
}

haylen::graphics2d::PartColors2D Converter<haylen::graphics2d::PartColors2D>::read(lua_State* L, int index) {
    ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    const Options fields(L, table, {TypeConverter2D::kPartColorFields});
    haylen::graphics2d::PartColors2D colors;
    fields.read("red", colors.red);
    fields.read("green", colors.green);
    fields.read("blue", colors.blue);
    fields.read("yellow", colors.yellow);
    return colors;
}

void Converter<haylen::graphics2d::SpriteEffect2D>::push(lua_State* L, const haylen::graphics2d::SpriteEffect2D& value) {
    lua_createtable(L, 0, 8);
    Stack::push(L, value.dissolve);
    lua_setfield(L, -2, "dissolve");
    Stack::push(L, value.dissolveEdge);
    lua_setfield(L, -2, "dissolveEdge");
    Stack::push(L, value.dissolveSize);
    lua_setfield(L, -2, "dissolveSize");
    Stack::push(L, value.dissolveColor);
    lua_setfield(L, -2, "dissolveColor");
    Stack::push(L, value.outlineWidth);
    lua_setfield(L, -2, "outlineWidth");
    Stack::push(L, value.outlineColor);
    lua_setfield(L, -2, "outlineColor");
    Stack::push(L, value.glowSize);
    lua_setfield(L, -2, "glowSize");
    Stack::push(L, value.glowColor);
    lua_setfield(L, -2, "glowColor");
}

haylen::graphics2d::SpriteEffect2D Converter<haylen::graphics2d::SpriteEffect2D>::read(lua_State* L, int index) {
    ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    const Options fields(L, table, {TypeConverter2D::kSpriteEffectFields});
    haylen::graphics2d::SpriteEffect2D effect;
    fields.read("dissolve", effect.dissolve);
    fields.read("dissolveEdge", effect.dissolveEdge);
    fields.read("dissolveSize", effect.dissolveSize);
    fields.read("dissolveColor", effect.dissolveColor);
    fields.read("outlineWidth", effect.outlineWidth);
    fields.read("outlineColor", effect.outlineColor);
    fields.read("glowSize", effect.glowSize);
    fields.read("glowColor", effect.glowColor);

    // Properties of sprites read effects outside a protected call, so a problem becomes a Lua error here.
    std::string problem;
    try {
        effect.validate();
    } catch (const std::invalid_argument& error) {
        problem = error.what();
    }

    if (!problem.empty()) {
        throw std::runtime_error(problem);
    }

    return effect;
}

haylen::graphics2d::DrawOrder2D TypeConverter2D::readDrawOrder(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields) {
    haylen::graphics2d::DrawOrder2D order;
    if (lua_isnoneornil(L, index)) {
        return order;
    }

    ValueCheck::requireType(L, index, LUA_TTABLE);
    // clang-format off
    Table::readFields(L, index, kDrawOrderFields, extraFields, [L, &order](std::string_view key) {
        if (key == "layer") {
            Table::readValue(L, key, order.layer);
        } else if (key == "depth") {
            Table::readValue(L, key, order.depth);
        } else if (key == "sortOffset") {
            Table::readValue(L, key, order.sortOffset);
        } else if (key == "sortId") {
            Table::readValue(L, key, order.sortId);
        } else if (key == "visibility") {
            Table::readValue(L, key, order.visibility);
        } else if (key == "blend") {
            Table::readValue(L, key, order.blend);
        } else if (key == "material") {
            Table::readValue(L, key, order.material);
        } else if (key == "partMask") {
            Table::readValue(L, key, order.partMask);
        } else if (key == "normalMap") {
            Table::readValue(L, key, order.normalMap);
        } else if (key == "specular") {
            Table::readValue(L, key, order.specular);
        } else if (key == "shininess") {
            Table::readValue(L, key, order.shininess);
        } else if (key == "emission") {
            Table::readValue(L, key, order.emission);
        } else if (key == "lightMask") {
            Table::readValue(L, key, order.lightMask);
        } else if (key == "unshaded") {
            Table::readValue(L, key, order.unshaded);
        } else if (key == "distortion") {
            Table::readValue(L, key, order.distortion);
        }
    });
    // clang-format on
    return order;
}

haylen::graphics2d::SpriteInstance2D TypeConverter2D::readSpriteInstance(lua_State* L, int index, const haylen::graphics::Texture& texture, haylen::graphics2d::SpriteInstance2D base, std::initializer_list<Table::FieldNames> extraFields) {
    ValueCheck::requireType(L, index, LUA_TTABLE);
    // clang-format off
    Table::readFields(L, index, kSpriteInstanceFields, extraFields, [L, &base](std::string_view key) {
        if (key == "x") {
            Table::readValue(L, key, base.position.x);
        } else if (key == "y") {
            Table::readValue(L, key, base.position.y);
        } else if (key == "width") {
            Table::readValue(L, key, base.size.x);
        } else if (key == "height") {
            Table::readValue(L, key, base.size.y);
        } else if (key == "source") {
            Table::readValue(L, key, base.source);
        } else if (key == "pivotX") {
            Table::readValue(L, key, base.pivot.x);
        } else if (key == "pivotY") {
            Table::readValue(L, key, base.pivot.y);
        } else if (key == "rotation") {
            Table::readValue(L, key, base.rotation);
        } else if (key == "tilt") {
            Table::readValue(L, key, base.tilt);
        } else if (key == "color") {
            Table::readValue(L, key, base.color);
        } else if (key == "flash") {
            Table::readValue(L, key, base.flash);
        } else if (key == "flipHorizontal") {
            Table::readValue(L, key, base.flip.horizontal);
        } else if (key == "flipVertical") {
            Table::readValue(L, key, base.flip.vertical);
        } else if (key == "flipDiagonal") {
            Table::readValue(L, key, base.flip.diagonal);
        }
    });
    // clang-format on

    if (base.size.isZero()) {
        base.size = base.source.isEmpty() ? texture.getSize() : base.source.getSize();
    }

    return base;
}

void TypeConverter2D::readRadii(lua_State* L, std::array<float, 4>& radii) {
    if (lua_type(L, -1) == LUA_TNUMBER) {
        radii.fill(Converter<float>::fromNumber(lua_tonumber(L, -1)));
        return;
    }

    if (lua_type(L, -1) != LUA_TTABLE || lua_rawlen(L, -1) != radii.size()) {
        throw std::invalid_argument("The option \"radius\" of a shape takes one radius for every corner or four, from the top-left corner clockwise.");
    }

    for (std::size_t corner = 0; corner < radii.size(); ++corner) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(corner + 1));
        Table::readValue(L, "radius", radii[corner]);
        lua_pop(L, 1);
    }
}

// A draw takes only a made polygon, since one read from a table in every frame would build its triangles again each time.
std::shared_ptr<const haylen::graphics2d::PolygonShape2D> TypeConverter2D::readPolygon(lua_State* L) {
    if (Userdata::test<haylen::graphics2d::PolygonShape2D>(L, -1) == nullptr) {
        throw std::invalid_argument("The option \"polygon\" takes a shape that \"graphics2d.newPolygon\" or \"graphics2d.newMorph\" made.");
    }

    return Userdata::checkShared<haylen::graphics2d::PolygonShape2D>(L, -1);
}

void TypeConverter2D::readShapeField(lua_State* L, std::string_view key, haylen::graphics2d::Shape2D& shape) {
    if (key == "kind") {
        Table::readValue(L, key, shape.kind);
    } else if (key == "polygon") {
        shape.polygon = readPolygon(L);
    } else if (key == "radius") {
        readRadii(L, shape.radii);
    } else if (key == "rotation") {
        Table::readValue(L, key, shape.rotation);
    } else if (key == "startAngle") {
        Table::readValue(L, key, shape.startAngle);
    } else if (key == "sweep") {
        Table::readValue(L, key, shape.sweep);
    } else if (key == "color") {
        Table::readValue(L, key, shape.color);
    } else if (key == "texture") {
        Table::readValue(L, key, shape.texture);
    } else if (key == "source") {
        Table::readValue(L, key, shape.source);
    } else if (key == "borderWidth") {
        Table::readValue(L, key, shape.borderWidth);
    } else if (key == "borderColor") {
        Table::readValue(L, key, shape.borderColor);
    } else if (key == "softness") {
        Table::readValue(L, key, shape.softness);
    }
}

} // namespace haylen::lua
