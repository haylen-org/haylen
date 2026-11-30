#include "haylen/lua/2d/TypeConverter2D.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

const TypeConverter::NameTable<haylen::graphics2d::Renderer2D::SortMode, 3> TypeConverter2D::kSortModes = {{{"layer", haylen::graphics2d::Renderer2D::SortMode::Layer}, {"depth", haylen::graphics2d::Renderer2D::SortMode::Depth}, {"y", haylen::graphics2d::Renderer2D::SortMode::Y}}};
const TypeConverter::NameTable<haylen::graphics2d::ImageBlend::Pattern, 6> TypeConverter2D::kBlendPatterns = {{{"dissolve", haylen::graphics2d::ImageBlend::Pattern::Dissolve}, {"pixelate", haylen::graphics2d::ImageBlend::Pattern::Pixelate}, {"radial", haylen::graphics2d::ImageBlend::Pattern::Radial}, {"iris", haylen::graphics2d::ImageBlend::Pattern::Iris}, {"pageTurn", haylen::graphics2d::ImageBlend::Pattern::PageTurn}, {"mask", haylen::graphics2d::ImageBlend::Pattern::Mask}}};
const TypeConverter::NameTable<haylen::graphics2d::SceneTransition::Kind, 24> TypeConverter2D::kTransitions = {{
    {"fade", haylen::graphics2d::SceneTransition::Kind::Fade}, {"crossFade", haylen::graphics2d::SceneTransition::Kind::CrossFade}, {"moveIn", haylen::graphics2d::SceneTransition::Kind::MoveIn}, {"slideIn", haylen::graphics2d::SceneTransition::Kind::SlideIn}, {"push", haylen::graphics2d::SceneTransition::Kind::Push}, {"shrinkGrow", haylen::graphics2d::SceneTransition::Kind::ShrinkGrow}, {"flipX", haylen::graphics2d::SceneTransition::Kind::FlipX}, {"flipY", haylen::graphics2d::SceneTransition::Kind::FlipY}, {"zoomFlip", haylen::graphics2d::SceneTransition::Kind::ZoomFlip}, {"rotoZoom", haylen::graphics2d::SceneTransition::Kind::RotoZoom}, {"jumpZoom", haylen::graphics2d::SceneTransition::Kind::JumpZoom}, {"splitColumns", haylen::graphics2d::SceneTransition::Kind::SplitColumns}, {"splitRows", haylen::graphics2d::SceneTransition::Kind::SplitRows}, {"turnOffTiles", haylen::graphics2d::SceneTransition::Kind::TurnOffTiles}, {"fadeTiles", haylen::graphics2d::SceneTransition::Kind::FadeTiles}, {"pageTurn", haylen::graphics2d::SceneTransition::Kind::PageTurn}, {"radialClockwise", haylen::graphics2d::SceneTransition::Kind::RadialClockwise}, {"radialCounterclockwise", haylen::graphics2d::SceneTransition::Kind::RadialCounterclockwise}, {"wipe", haylen::graphics2d::SceneTransition::Kind::Wipe}, {"inOut", haylen::graphics2d::SceneTransition::Kind::InOut}, {"outIn", haylen::graphics2d::SceneTransition::Kind::OutIn}, {"iris", haylen::graphics2d::SceneTransition::Kind::Iris}, {"dissolve", haylen::graphics2d::SceneTransition::Kind::Dissolve}, {"pixelate", haylen::graphics2d::SceneTransition::Kind::Pixelate},
}};
const TypeConverter::NameTable<haylen::graphics2d::SceneTransition::Direction, 8> TypeConverter2D::kDirections = {{{"left", haylen::graphics2d::SceneTransition::Direction::Left}, {"right", haylen::graphics2d::SceneTransition::Direction::Right}, {"up", haylen::graphics2d::SceneTransition::Direction::Up}, {"down", haylen::graphics2d::SceneTransition::Direction::Down}, {"upLeft", haylen::graphics2d::SceneTransition::Direction::UpLeft}, {"upRight", haylen::graphics2d::SceneTransition::Direction::UpRight}, {"downLeft", haylen::graphics2d::SceneTransition::Direction::DownLeft}, {"downRight", haylen::graphics2d::SceneTransition::Direction::DownRight}}};

void Converter<haylen::graphics2d::PartColors>::push(lua_State* L, const haylen::graphics2d::PartColors& value) {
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

haylen::graphics2d::PartColors Converter<haylen::graphics2d::PartColors>::read(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    Table::checkFields(L, table, {TypeConverter2D::kPartColorFields});
    haylen::graphics2d::PartColors colors;
    Table::readField(L, table, "red", colors.red);
    Table::readField(L, table, "green", colors.green);
    Table::readField(L, table, "blue", colors.blue);
    Table::readField(L, table, "yellow", colors.yellow);
    return colors;
}

void Converter<haylen::graphics2d::SpriteEffect>::push(lua_State* L, const haylen::graphics2d::SpriteEffect& value) {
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

haylen::graphics2d::SpriteEffect Converter<haylen::graphics2d::SpriteEffect>::read(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    Table::checkFields(L, table, {TypeConverter2D::kSpriteEffectFields});
    haylen::graphics2d::SpriteEffect effect;
    Table::readField(L, table, "dissolve", effect.dissolve);
    Table::readField(L, table, "dissolveEdge", effect.dissolveEdge);
    Table::readField(L, table, "dissolveSize", effect.dissolveSize);
    Table::readField(L, table, "dissolveColor", effect.dissolveColor);
    Table::readField(L, table, "outlineWidth", effect.outlineWidth);
    Table::readField(L, table, "outlineColor", effect.outlineColor);
    Table::readField(L, table, "glowSize", effect.glowSize);
    Table::readField(L, table, "glowColor", effect.glowColor);

    // Properties of sprites read effects outside a protected call, so a problem becomes a Lua error here.
    std::string problem;
    try {
        effect.validate();
    } catch (const std::invalid_argument& error) {
        problem = error.what();
    }

    if (!problem.empty()) {
        luaL_error(L, "%s", problem.c_str());
    }

    return effect;
}

haylen::graphics2d::DrawOrder TypeConverter2D::readDrawOrder(lua_State* L, int index, std::initializer_list<Table::FieldNames> extraFields) {
    haylen::graphics2d::DrawOrder order;
    if (lua_isnoneornil(L, index)) {
        return order;
    }

    luaL_checktype(L, index, LUA_TTABLE);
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

haylen::graphics2d::SpriteInstance TypeConverter2D::readSpriteInstance(lua_State* L, int index, const haylen::graphics::Texture& texture, haylen::graphics2d::SpriteInstance base, std::initializer_list<Table::FieldNames> extraFields) {
    luaL_checktype(L, index, LUA_TTABLE);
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

} // namespace haylen::lua
