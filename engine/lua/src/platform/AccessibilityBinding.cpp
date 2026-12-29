#include "platform/AccessibilityBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/EventsBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextCurve.hpp"

namespace haylen::lua::platform {

// The settings are a table with the text scale and the double click interval, which read with the shortest decimal form of their floats, a boolean for each preference and the forced colors, which are `false` while the system forces none and otherwise a table of a color for each role.
void AccessibilityBinding::pushSettings(lua_State* L, const haylen::platform::AccessibilitySettings& value) {
    lua_createtable(L, 0, 7);
    lua::Stack::push(L, haylen::core::JsonNumber::fromFloat(value.textScale));
    lua_setfield(L, -2, "textScale");
    lua::Stack::push(L, haylen::core::JsonNumber::fromFloat(value.doubleClickInterval));
    lua_setfield(L, -2, "doubleClickInterval");
    lua::Stack::push(L, haylen::core::JsonNumber::fromFloat(value.doubleTapInterval));
    lua_setfield(L, -2, "doubleTapInterval");
    lua::Stack::push(L, haylen::core::JsonNumber::fromFloat(value.longPressDuration));
    lua_setfield(L, -2, "longPressDuration");
    for (const auto& [name, flag] : {std::pair{"reducedMotion", value.reducedMotion}, std::pair{"highContrast", value.highContrast}, std::pair{"reducedTransparency", value.reducedTransparency}, std::pair{"screenReader", value.screenReader}}) {
        lua::Stack::push(L, flag);
        lua_setfield(L, -2, name);
    }

    if (!value.forcedColors) {
        lua::Stack::push(L, false);
        lua_setfield(L, -2, "forcedColors");
        return;
    }

    lua_createtable(L, 0, static_cast<int>(haylen::platform::SystemColors::kRoleCount));
    for (const auto& [name, role] : haylen::core::EnumNames<haylen::platform::SystemColors::Role>::kNames) {
        lua::Stack::push(L, value.forcedColors->get(role));
        lua_setfield(L, -2, std::string(name).c_str());
    }

    lua_setfield(L, -2, "forcedColors");
}

void AccessibilityBinding::pushSettingsChanged(lua_State* L, const haylen::platform::Accessibility::AccessibilitySettingsChanged& event) {
    pushSettings(L, event.settings);
}

int AccessibilityBinding::settings(lua_State* L) {
    pushSettings(L, lua::Runtime::getEngine(L).getAccessibility().getSettings());
    return 1;
}

// Returns the size in points that the system draws text of a size in points with `scaleText(points, family)`, by the text size of the system for the family of text, which is `body` without one.
int AccessibilityBinding::scaleText(lua_State* L) {
    const auto points = lua::Stack::read<float>(L, 1);
    if (!(points >= 0.0F) || !std::isfinite(points)) {
        throw std::runtime_error("The text size is not a number of points that is 0 or larger. Pass the size of the text in points, such as 16.");
    }

    const haylen::platform::TextCurve::Family family = lua_isnoneornil(L, 2) ? haylen::platform::TextCurve::Family::Body : lua::Stack::read<haylen::platform::TextCurve::Family>(L, 2);
    const float scaled = lua::Runtime::getEngine(L).getAccessibility().getSettings().textCurve.apply(family, points);
    lua::Stack::push(L, haylen::core::JsonNumber::fromFloat(scaled));
    return 1;
}

// Says a text with `announce(text, {interrupt})`, after what the screen reader says now, or at once with `interrupt`.
int AccessibilityBinding::announce(lua_State* L) {
    const auto text = lua::Stack::read<std::string_view>(L, 1);
    bool interrupt = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kAnnounceOptions});
        fields.read("interrupt", interrupt);
    }

    lua::Runtime::getEngine(L).getAccessibility().announce(text, interrupt);
    return 0;
}

// An element is a table with its id, the id of its parent, its role, the name that the app gives its role, its label, value and hint, its bounds in design units, a boolean for each state it is in, the list of its actions and the number of the native view that it shows.
void AccessibilityBinding::pushElement(lua_State* L, const haylen::platform::AccessibilityElement& element) {
    const haylen::graphics::Viewport& viewport = lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>();
    lua_createtable(L, 0, 19);
    lua::Stack::push(L, element.id);
    lua_setfield(L, -2, "id");
    lua::Stack::push(L, element.parent);
    lua_setfield(L, -2, "parent");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::AccessibilityElement::Role>::name(element.role));
    lua_setfield(L, -2, "role");
    for (const auto& [name, text] : {std::pair{"roleDescription", &element.roleDescription}, std::pair{"label", &element.label}, std::pair{"value", &element.value}, std::pair{"hint", &element.hint}}) {
        lua::Stack::push(L, *text);
        lua_setfield(L, -2, name);
    }

    const haylen::math::Rect2D bounds = haylen::math::Rect2D::fromMinMax(viewport.toDesign(element.bounds.getMin()), viewport.toDesign(element.bounds.getMax()));
    lua::Stack::push(L, bounds);
    lua_setfield(L, -2, "bounds");
    for (const auto& [name, state] : haylen::core::EnumNames<haylen::platform::AccessibilityElement::State>::kNames) {
        lua::Stack::push(L, element.has(state));
        lua_setfield(L, -2, std::string(name).c_str());
    }

    lua_createtable(L, 4, 0);
    lua_Integer count = 0;
    for (const auto& [name, action] : haylen::core::EnumNames<haylen::platform::AccessibilityElement::Action>::kNames) {
        if (element.can(action)) {
            lua::Stack::push(L, name);
            lua_rawseti(L, -2, ++count);
        }
    }

    lua_setfield(L, -2, "actions");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::platform::AccessibilityElement::Live>::name(element.live));
    lua_setfield(L, -2, "live");
    if (element.nativeView != 0) {
        lua::Stack::push(L, element.nativeView);
        lua_setfield(L, -2, "nativeView");
    }

    if (element.itemCount != 0) {
        lua::Stack::push(L, element.itemCount);
        lua_setfield(L, -2, "itemCount");
        lua::Stack::push(L, element.itemsShown);
        lua_setfield(L, -2, "itemsShown");
    }

    if (element.scrollShown > 0.0F) {
        lua::Stack::push(L, element.scrollPosition);
        lua_setfield(L, -2, "scrollPosition");
        lua::Stack::push(L, element.scrollShown);
        lua_setfield(L, -2, "scrollShown");
    }

    if (element.itemPlace != 0) {
        lua::Stack::push(L, element.itemPlace);
        lua_setfield(L, -2, "itemPlace");
    }

    if (!element.text.graphemes.empty()) {
        pushText(L, element.text);
        lua_setfield(L, -2, "text");
    }
}

// The text of an element is a table with the count of its characters, the places among them where words and lines start and its selection, each from 0 as the selections of text fields count.
void AccessibilityBinding::pushText(lua_State* L, const haylen::platform::AccessibilityElement::TextRuns& text) {
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, static_cast<lua_Integer>(text.graphemes.size()));
    lua_setfield(L, -2, "characters");
    for (const auto& [name, places] : {std::pair{"wordStarts", &text.wordStarts}, std::pair{"lineStarts", &text.lineStarts}}) {
        lua_createtable(L, static_cast<int>(places->size()), 0);
        for (std::size_t index = 0; index < places->size(); ++index) {
            lua::Stack::push(L, static_cast<lua_Integer>((*places)[index]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, name);
    }

    lua::Stack::push(L, static_cast<lua_Integer>(text.selectionStart));
    lua_setfield(L, -2, "selectionStart");
    lua::Stack::push(L, static_cast<lua_Integer>(text.selectionEnd));
    lua_setfield(L, -2, "selectionEnd");
}

// Returns the elements of the last frame in the order screen readers move through them, which the UI builds while a screen reader runs or `setTreeEnabled` turned the tree on.
int AccessibilityBinding::elements(lua_State* L) {
    const std::span<const haylen::platform::AccessibilityElement> tree = lua::Runtime::getEngine(L).getAccessibility().getElements();
    lua_createtable(L, static_cast<int>(tree.size()), 0);
    for (std::size_t index = 0; index < tree.size(); ++index) {
        pushElement(L, tree[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int AccessibilityBinding::focused(lua_State* L) {
    const std::uint64_t id = lua::Runtime::getEngine(L).getAccessibility().getFocused();
    if (id == 0) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, id);
    }

    return 1;
}

// Asks an element for an action with `perform(id, action, {selectionStart, selectionEnd, text})`, the way a screen reader does, which the UI performs at its next frame. The selection names characters of the text of the element, and `setSelection` and `replaceText` take it with the new text.
int AccessibilityBinding::perform(lua_State* L) {
    const auto id = lua::Stack::read<std::uint64_t>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const std::optional<haylen::platform::AccessibilityElement::Action> action = haylen::core::EnumNames<haylen::platform::AccessibilityElement::Action>::fromName(name);
    if (!action) {
        throw std::runtime_error(std::format("The accessibility action \"{}\" is unknown. It is \"focus\", \"activate\", \"increment\", \"decrement\", \"setSelection\", \"replaceText\", \"longPress\", \"scrollIntoView\", \"scrollForward\" or \"scrollBackward\".", name));
    }

    haylen::platform::Accessibility::Request request{.element = id, .action = *action};
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kPerformOptions});
        fields.read("selectionStart", request.selectionStart);
        request.selectionEnd = request.selectionStart;
        fields.read("selectionEnd", request.selectionEnd);
        fields.read("text", request.text);
    }

    if (request.selectionStart > request.selectionEnd) {
        throw std::runtime_error("The selection of an accessibility action starts after it ends. Pass a \"selectionStart\" that is not past \"selectionEnd\".");
    }

    lua::Runtime::getEngine(L).getAccessibility().perform(std::move(request));
    return 0;
}

int AccessibilityBinding::setTreeEnabled(lua_State* L) {
    lua::Runtime::getEngine(L).getAccessibility().setTreeEnabled(lua::Stack::read<bool>(L, 1));
    return 0;
}

int AccessibilityBinding::treeEnabled(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getAccessibility().isTreeEnabled());
    return 1;
}

int AccessibilityBinding::setOutputMirrorEnabled(lua_State* L) {
    lua::Runtime::getEngine(L).getAccessibility().setOutputMirrorEnabled(lua::Stack::read<bool>(L, 1));
    return 0;
}

int AccessibilityBinding::outputMirrorEnabled(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getAccessibility().isOutputMirrorEnabled());
    return 1;
}

int AccessibilityBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"settings", &lua::Binding::native<&settings>},
        {"scaleText", &lua::Binding::native<&scaleText>},
        {"announce", &lua::Binding::native<&announce>},
        {"elements", &lua::Binding::native<&elements>},
        {"focused", &lua::Binding::native<&focused>},
        {"perform", &lua::Binding::native<&perform>},
        {"setTreeEnabled", &lua::Binding::native<&setTreeEnabled>},
        {"treeEnabled", &lua::Binding::native<&treeEnabled>},
        {"setOutputMirrorEnabled", &lua::Binding::native<&setOutputMirrorEnabled>},
        {"outputMirrorEnabled", &lua::Binding::native<&outputMirrorEnabled>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void AccessibilityBinding::install(lua_State* L) {
    lua::core::EventsBinding::addPayload<haylen::platform::Accessibility::AccessibilitySettingsChanged>(&pushSettingsChanged);
    lua::Binding::preload(L, "haylen.accessibility", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::platform
