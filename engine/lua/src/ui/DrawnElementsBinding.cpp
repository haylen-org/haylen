#include "ui/DrawnElementsBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/Gui.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

using Element = haylen::platform::AccessibilityElement;

// An app may describe its elements every frame, and the node keeps what it had when nothing changed.
int DrawnElementsBinding::describe(lua_State* L) {
    haylen::ui::Gui& gui = UiBinding::checkGui(L);
    const auto id = lua::Stack::read<std::string_view>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);

    const auto count = static_cast<std::size_t>(lua_rawlen(L, 3));
    std::vector<haylen::ui::DrawnElements::Element> elements(count);
    for (std::size_t index = 0; index < count; ++index) {
        if (lua_rawgeti(L, 3, static_cast<lua_Integer>(index + 1)) != LUA_TTABLE) {
            throw std::invalid_argument(std::format("The list of \"describeElements\" holds element tables, not a {}.", luaL_typename(L, -1)));
        }

        haylen::ui::DrawnElements::Element& element = elements[index];
        lua::Table::readFields(L, -1, kFields, {}, [L, &element](std::string_view key) { readField(L, key, element); });
        lua_pop(L, 1);
    }

    gui.describeElements(id, std::move(elements));
    return 0;
}

void DrawnElementsBinding::readField(lua_State* L, std::string_view key, haylen::ui::DrawnElements::Element& element) {
    if (key == "id") {
        lua::Table::readValue(L, key, element.id);
    } else if (key == "parent") {
        lua::Table::readValue(L, key, element.parent);
    } else if (key == "bounds") {
        element.bounds = lua::Stack::read<haylen::math::Rect2D>(L, -1);
    } else if (key == "role") {
        lua::Table::readValue(L, key, element.role);
    } else if (key == "roleDescription") {
        lua::Table::readValue(L, key, element.roleDescription);
    } else if (key == "label") {
        lua::Table::readValue(L, key, element.label);
    } else if (key == "value") {
        lua::Table::readValue(L, key, element.value);
    } else if (key == "hint") {
        lua::Table::readValue(L, key, element.hint);
    } else if (key == "disabled") {
        readState(L, key, Element::Disabled, element);
    } else if (key == "checked") {
        readState(L, key, Element::Checked, element);
    } else if (key == "selected") {
        readState(L, key, Element::Selected, element);
    } else if (key == "expanded") {
        readState(L, key, Element::Expanded, element);
    } else if (key == "busy") {
        readState(L, key, Element::Busy, element);
    } else if (key == "actions") {
        readActions(L, element);
    }
}

void DrawnElementsBinding::readState(lua_State* L, std::string_view key, Element::State state, haylen::ui::DrawnElements::Element& element) {
    bool set = false;
    lua::Table::readValue(L, key, set);
    if (set) {
        element.states |= state;
    }
}

void DrawnElementsBinding::readActions(lua_State* L, haylen::ui::DrawnElements::Element& element) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The \"actions\" of an element of \"describeElements\" are a list of names, such as {\"activate\"}.");
    }

    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_rawgeti(L, -1, index);
        Element::Action action = Element::Activate;
        lua::Table::readValue(L, "actions", action);
        element.actions |= action;
        lua_pop(L, 1);
    }
}

} // namespace haylen::lua::ui
