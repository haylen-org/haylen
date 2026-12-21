#include "ui/ScriptedComponent.hpp"

#include <lua.hpp>

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

ScriptedComponent::ScriptedComponent(std::shared_ptr<const Kind> value) : kind(std::move(value)) {
    values.reserve(kind->properties.size());
    for (const PropertySlots::Property& property : kind->properties) {
        values.push_back(property.defaultValue);
    }
}

// The nodes of a kind whose owner ended, such as by a module that reloads, keep the tree that they made last.
haylen::core::Json ScriptedComponent::makeChildren() {
    lua::Runtime::protectedRun(kind->main, [this](lua_State* L) { build(L); });
    return madeChildren;
}

void ScriptedComponent::build(lua_State* L) {
    if (!kind->build->push(L)) {
        return;
    }

    lua_createtable(L, 0, static_cast<int>(kind->properties.size()));
    for (std::size_t slot = 0; slot < kind->properties.size(); ++slot) {
        lua::VariantConverter::push(L, values[slot]);
        lua_setfield(L, -2, kind->properties[slot].name.c_str());
    }

    lua_call(L, 1, 1);
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(std::format("The function \"build\" of the component kind \"{}\" returns the node table of the tree of a node, not a {}.", kind->name, luaL_typename(L, -1)));
    }

    haylen::core::Json tree = UiBinding::convertComponentTree(L, -1, kind->name);
    lua_pop(L, 1);
    madeChildren = haylen::core::Json::array({std::move(tree)});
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
