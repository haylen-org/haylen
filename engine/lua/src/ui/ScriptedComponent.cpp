#include "ui/ScriptedComponent.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

bool ScriptedComponent::Kind::takeOver(Shared& added) {
    auto* const fresh = dynamic_cast<Kind*>(&added);
    if (fresh == nullptr) {
        return false;
    }

    properties = std::move(fresh->properties);
    build = std::move(fresh->build);
    paint = std::move(fresh->paint);
    return true;
}

ScriptedComponent::ScriptedComponent(std::shared_ptr<const Kind> value) : kind(std::move(value)) {
    values.reserve(kind->properties.size());
    for (const PropertySlots::Property& property : kind->properties) {
        values.push_back(property.defaultValue);
    }
}

// The nodes of a kind whose owner ended keep the tree that they made last.
haylen::core::Json ScriptedComponent::makeChildren() {
    if (kind->build == nullptr) {
        return haylen::core::Json::array();
    }

    lua::Runtime::protectedRun(kind->main, [this](lua_State* L) { build(L); });
    return madeChildren;
}

void ScriptedComponent::build(lua_State* L) {
    if (!kind->build->push(L)) {
        return;
    }

    pushProperties(L);
    lua_call(L, 1, 1);
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(std::format("The function \"build\" of the component kind \"{}\" returns the node table of the tree of a node, not a {}.", kind->name, luaL_typename(L, -1)));
    }

    haylen::core::Json tree = UiBinding::convertComponentTree(L, -1, kind->name);
    lua_pop(L, 1);
    madeChildren = haylen::core::Json::array({std::move(tree)});
}

void ScriptedComponent::pushProperties(lua_State* L) const {
    lua_createtable(L, 0, static_cast<int>(kind->properties.size()));
    for (std::size_t slot = 0; slot < kind->properties.size(); ++slot) {
        lua::VariantConverter::push(L, values[slot]);
        lua_setfield(L, -2, kind->properties[slot].name.c_str());
    }
}

// The node records its drawings only in a frame whose paint changed, and a node of a kind whose owner ended keeps the drawings that it recorded last.
void ScriptedComponent::paint(haylen::ui::PaintContext& paintContext, haylen::ui::Painter&) {
    if (kind->paint == nullptr) {
        drawings.clear();
        return;
    }

    const haylen::math::Rect2D& content = paintContext.getContent();
    lua::Runtime::protectedRun(kind->main, [this, &content](lua_State* L) { record(L, content); });
}

// The list plays with the highlight, which records again after every paint and whenever the boxes of the node and its parts change, so a hover replays the boxes of the parts without calling Lua.
void ScriptedComponent::paintHighlight(haylen::ui::PaintContext& paintContext, haylen::ui::Painter& painter) {
    drawings.play(paintContext, painter, getStyle());
}

// The function fills one list, which the node reads in one pass once it returns, so no drawing crosses into C++ on its own.
void ScriptedComponent::record(lua_State* L, const haylen::math::Rect2D& content) {
    if (!kind->paint->push(L)) {
        return;
    }

    drawings.clear();
    const int function = lua_gettop(L);
    lua_createtable(L, 16, 0);
    lua_insert(L, function);
    pushProperties(L);
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, 0.0F);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, 0.0F);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, content.width);
    lua_setfield(L, -2, "width");
    lua::Stack::push(L, content.height);
    lua_setfield(L, -2, "height");
    lua_pushvalue(L, function);
    pushStyle(L);
    lua_call(L, 4, 0);

    const lua_Integer count = luaL_len(L, function);
    for (lua_Integer index = 1; index <= count; ++index) {
        if (lua_rawgeti(L, function, index) != LUA_TTABLE) {
            throw std::invalid_argument(std::format("The function \"paint\" of the component kind \"{}\" fills its list with drawing tables, not a {}.", kind->name, luaL_typename(L, -1)));
        }

        readDrawing(L, lua_gettop(L));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

// The style holds the values of the style properties of the node by their names and a table of the values of each part under the name of the part, which no style property takes.
void ScriptedComponent::pushStyle(lua_State* L) const {
    const haylen::ui::KindDescriptor& descriptor = getKindDescriptor();
    const std::span<const haylen::ui::StyleProperty> declared = descriptor.getStyleProperties();
    const std::span<const std::string> parts = descriptor.getParts();
    const haylen::ui::ResolvedStyle& style = getStyle();
    lua_createtable(L, 0, static_cast<int>(declared.size() + parts.size()));
    pushStyleValues(L, declared, style.getNode());
    for (std::size_t index = 0; index < parts.size(); ++index) {
        lua_createtable(L, 0, static_cast<int>(declared.size()));
        pushStyleValues(L, declared, style.getPart(index));
        lua_setfield(L, -2, parts[index].c_str());
    }
}

void ScriptedComponent::pushStyleValues(lua_State* L, std::span<const haylen::ui::StyleProperty> declared, const haylen::ui::ResolvedStyle::Part& part) {
    for (std::size_t index = 0; index < declared.size(); ++index) {
        const haylen::ui::StyleProperty::Resolved& value = part.properties[index];
        if (declared[index].isColor()) {
            lua::Stack::push(L, value.color);
        } else {
            lua::Stack::push(L, value.number);
        }

        lua_setfield(L, -2, declared[index].name.c_str());
    }
}

void ScriptedComponent::readDrawing(lua_State* L, int entry) {
    haylen::ui::PaintList::Kind drawn = haylen::ui::PaintList::Kind::Shape;
    lua_getfield(L, entry, "draw");
    lua::Table::readValue(L, "draw", drawn);
    lua_pop(L, 1);

    switch (drawn) {
    case haylen::ui::PaintList::Kind::Shape: {
        haylen::graphics2d::Shape2D shape{.bounds = readBounds(L, entry, "shape")};
        lua::Table::readFields(L, entry, lua::TypeConverter2D::kShapeFields, {kDrawFields, kBoundsFields}, [L, &shape](std::string_view field) { lua::TypeConverter2D::readShapeField(L, field, shape); });
        drawings.add(std::move(shape));
        break;
    }
    case haylen::ui::PaintList::Kind::Text: {
        haylen::ui::PaintList::Text text{.bounds = readBounds(L, entry, "text")};
        lua::Table::readFields(L, entry, kTextFields, {kDrawFields, kBoundsFields}, [this, L, &text](std::string_view field) { readTextField(L, field, text); });
        drawings.add(std::move(text));
        break;
    }
    case haylen::ui::PaintList::Kind::Image: {
        haylen::ui::PaintList::Image image{.bounds = readBounds(L, entry, "image")};
        lua::Table::readFields(L, entry, kImageFields, {kDrawFields, kBoundsFields}, [L, &image](std::string_view field) { readImageField(L, field, image); });
        drawings.add(std::move(image));
        break;
    }
    case haylen::ui::PaintList::Kind::Line: {
        haylen::ui::PaintList::Line line;
        lua::Table::readFields(L, entry, kLineFields, {kDrawFields}, [this, L, &line](std::string_view field) { readLineField(L, field, line); });
        drawings.add(std::move(line));
        break;
    }
    case haylen::ui::PaintList::Kind::Polygon: {
        haylen::ui::PaintList::Polygon polygon;
        lua::Table::readFields(L, entry, kPolygonFields, {kDrawFields}, [this, L, &polygon](std::string_view field) { readPolygonField(L, field, polygon); });
        drawings.add(std::move(polygon));
        break;
    }
    case haylen::ui::PaintList::Kind::Box: {
        haylen::ui::PaintList::Box box{.bounds = readBounds(L, entry, "box")};
        if (lua_getfield(L, entry, "part") == LUA_TNIL) {
            throw std::invalid_argument(std::format("A \"box\" drawing of the component kind \"{}\" needs its \"part\", the part of the style of the kind whose box it draws.", kind->name));
        }

        lua_pop(L, 1);
        lua::Table::readFields(L, entry, kBoxFields, {kDrawFields, kBoundsFields}, [this, L, &box](std::string_view) { box.part = readPart(L); });
        drawings.add(box);
        break;
    }
    case haylen::ui::PaintList::Kind::Clip: {
        haylen::ui::PaintList::Clip clip{.bounds = readBounds(L, entry, "clip")};
        lua::Table::readFields(L, entry, kClipFields, {kDrawFields, kBoundsFields}, [L, &clip](std::string_view field) { lua::Table::readValue(L, field, clip.radius); });
        drawings.add(clip);
        break;
    }
    case haylen::ui::PaintList::Kind::Unclip:
        lua::Table::readFields(L, entry, {}, {kDrawFields}, [](std::string_view) {});
        drawings.add(haylen::ui::PaintList::Unclip{});
        break;
    }
}

haylen::math::Rect2D ScriptedComponent::readBounds(lua_State* L, int entry, std::string_view drawn) const {
    if (lua_getfield(L, entry, "bounds") == LUA_TNIL) {
        throw std::invalid_argument(std::format("A \"{}\" drawing of the component kind \"{}\" needs its \"bounds\", a rectangle from the top-left corner of the node.", drawn, kind->name));
    }

    const haylen::math::Rect2D bounds = lua::Stack::read<haylen::math::Rect2D>(L, -1);
    lua_pop(L, 1);
    return bounds;
}

void ScriptedComponent::readTextField(lua_State* L, std::string_view field, haylen::ui::PaintList::Text& text) const {
    if (field == "text") {
        lua::Table::readValue(L, field, text.text);
    } else if (field == "font") {
        lua::Table::readValue(L, field, text.font);
    } else if (field == "color") {
        haylen::math::Color color;
        lua::Table::readValue(L, field, color);
        text.color = color;
    } else if (field == "part") {
        text.part = readPart(L);
    } else if (field == "align") {
        lua::Table::readValue(L, field, text.align);
    }
}

// A drawing names a part of the kind by its name, which the parts of every node, such as `focusRing`, share.
std::size_t ScriptedComponent::readPart(lua_State* L) const {
    std::string name;
    lua::Table::readValue(L, "part", name);
    const std::span<const std::string> parts = getKindDescriptor().getParts();
    const auto found = std::ranges::find(parts, name);
    if (found == parts.end()) {
        throw std::invalid_argument(std::format("A drawing of the component kind \"{}\" names the part \"{}\", which the \"parts\" of the kind do not hold.", kind->name, name));
    }

    return static_cast<std::size_t>(found - parts.begin());
}

void ScriptedComponent::readImageField(lua_State* L, std::string_view field, haylen::ui::PaintList::Image& image) {
    if (field == "image") {
        lua::Table::readValue(L, field, image.image);
    } else if (field == "tint") {
        lua::Table::readValue(L, field, image.tint);
    } else if (field == "radius") {
        lua::Table::readValue(L, field, image.radius);
    }
}

void ScriptedComponent::readLineField(lua_State* L, std::string_view field, haylen::ui::PaintList::Line& line) const {
    if (field == "points") {
        readPoints(L, line.points);
    } else if (field == "width") {
        lua::Table::readValue(L, field, line.width);
    } else if (field == "color") {
        lua::Table::readValue(L, field, line.color);
    } else if (field == "closed") {
        lua::Table::readValue(L, field, line.closed);
    }
}

void ScriptedComponent::readPolygonField(lua_State* L, std::string_view field, haylen::ui::PaintList::Polygon& polygon) const {
    if (field == "points") {
        readPoints(L, polygon.points);
    } else if (field == "color") {
        lua::Table::readValue(L, field, polygon.color);
    }
}

// The points are one flat list of numbers, x then y, so a long line reads without a table for each point.
void ScriptedComponent::readPoints(lua_State* L, std::vector<haylen::math::Vec2>& points) const {
    const lua_Integer count = lua_istable(L, -1) ? static_cast<lua_Integer>(lua_rawlen(L, -1)) : -1;
    if (count < 0 || count % 2 != 0) {
        throw std::invalid_argument(std::format("The \"points\" of a drawing of the component kind \"{}\" are one list of numbers, x then y for each point.", kind->name));
    }

    points.resize(static_cast<std::size_t>(count / 2));
    for (lua_Integer index = 0; index < count; index += 2) {
        lua_rawgeti(L, -1, index + 1);
        lua::Table::readValue(L, "points", points[static_cast<std::size_t>(index / 2)].x);
        lua_rawgeti(L, -2, index + 2);
        lua::Table::readValue(L, "points", points[static_cast<std::size_t>(index / 2)].y);
        lua_pop(L, 2);
    }
}

haylen::math::Vec2 ScriptedComponent::measureContent(haylen::ui::LayoutContext& layout, const haylen::ui::Constraints& constraints) {
    haylen::math::Vec2 size;
    for (haylen::ui::Component* child : getLayoutChildren()) {
        size = child->measure(layout, constraints);
    }

    return size;
}

void ScriptedComponent::arrangeContent(haylen::ui::LayoutContext& layout, const haylen::math::Rect2D& bounds) {
    for (haylen::ui::Component* child : getLayoutChildren()) {
        child->arrange(layout, bounds);
    }
}

void ScriptedComponent::render(haylen::ui::Context& context, const haylen::math::Rect2D&) {
    drawChildren(context);
}

} // namespace haylen::lua::ui
