// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a75d7ad377955d4a2def4fccce775a5280a13974c052d13e96fd8e4fec820968`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/ui/AccessibilityElementsProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.AccessibilityElements` that a Lua table gives, calling the method of the table with the name of each function. Where an accessibility provider adds the elements that screen readers read for what it draws, which the UI hands it for the duration of the call.
class ScriptedAccessibilityElementsProvider final : public haylen::ui::AccessibilityElementsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAccessibilityElementsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.AccessibilityElements";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add"});
    }

    void add(const haylen::platform::AccessibilityClient::Element& element) override {
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            pushPlatformAccessibilityElement(L, element);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushPlatformAccessibilityElement(lua_State* L, const haylen::platform::AccessibilityClient::Element& value) {
        lua_createtable(L, 0, 25);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.parent);
        lua_setfield(L, -2, "parent");
        haylen::lua::Stack::push(L, value.order);
        lua_setfield(L, -2, "order");
        haylen::lua::Stack::push(L, value.bounds);
        lua_setfield(L, -2, "bounds");
        haylen::lua::Stack::push(L, value.offset);
        lua_setfield(L, -2, "offset");
        haylen::lua::Stack::push(L, value.role);
        lua_setfield(L, -2, "role");
        haylen::lua::Stack::push(L, value.roleDescription);
        lua_setfield(L, -2, "roleDescription");
        haylen::lua::Stack::push(L, value.label);
        lua_setfield(L, -2, "label");
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
        haylen::lua::Stack::push(L, value.hint);
        lua_setfield(L, -2, "hint");
        haylen::lua::Stack::push(L, value.longPressName);
        lua_setfield(L, -2, "longPressName");
        haylen::lua::Stack::push(L, value.states);
        lua_setfield(L, -2, "states");
        haylen::lua::Stack::push(L, value.actions);
        lua_setfield(L, -2, "actions");
        haylen::lua::Stack::push(L, value.live);
        lua_setfield(L, -2, "live");
        haylen::lua::Stack::push(L, value.nativeView);
        lua_setfield(L, -2, "nativeView");
        pushU32List(L, value.graphemes);
        lua_setfield(L, -2, "graphemes");
        pushU32List(L, value.wordStarts);
        lua_setfield(L, -2, "wordStarts");
        pushU32List(L, value.lineStarts);
        lua_setfield(L, -2, "lineStarts");
        haylen::lua::Stack::push(L, value.selectionStart);
        lua_setfield(L, -2, "selectionStart");
        haylen::lua::Stack::push(L, value.selectionEnd);
        lua_setfield(L, -2, "selectionEnd");
        haylen::lua::Stack::push(L, value.itemCount);
        lua_setfield(L, -2, "itemCount");
        haylen::lua::Stack::push(L, value.itemPlace);
        lua_setfield(L, -2, "itemPlace");
        haylen::lua::Stack::push(L, value.itemsShown);
        lua_setfield(L, -2, "itemsShown");
        haylen::lua::Stack::push(L, value.scrollPosition);
        lua_setfield(L, -2, "scrollPosition");
        haylen::lua::Stack::push(L, value.scrollShown);
        lua_setfield(L, -2, "scrollShown");
    }

    static void pushU32List(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::ui
