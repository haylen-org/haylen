// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c1bee3ad1e4640da123199f9bca768351c8c99a1237265c387e798a617c50141`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Accessibility` that a Lua table gives, calling the method of the table with the name of each function. The screen reader of the platform, which reads the tree of accessible elements of the interface of the app and says its announcements. The engine hands the platform the elements that changed since the last update, each known by an id that stays the same while it lives, and the platform reports the actions of the reader to the engine.
class ScriptedAccessibilityProvider final : public haylen::platform::AccessibilityProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAccessibilityProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Accessibility";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"isWanted", "update", "announce", "setOutputMirror"});
    }

    [[nodiscard]] bool isWanted(std::uint32_t output) noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isWanted", [&](lua_State* L) {
                haylen::lua::Stack::push(L, output);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void update(const haylen::platform::AccessibilityClient::Update& update) override {
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            pushPlatformAccessibilityUpdate(L, update);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void announce(std::string_view text, haylen::platform::AccessibilityClient::Live live) noexcept override {
        try {
            // clang-format off
            runMethod("announce", [&](lua_State* L) {
                haylen::lua::Stack::push(L, text);
                haylen::lua::Stack::push(L, live);
                callMethod(L, 2, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setOutputMirror(const haylen::platform::AccessibilityClient::OutputMirror& mirror) override {
        // clang-format off
        runMethod("setOutputMirror", [&](lua_State* L) {
            pushPlatformAccessibilityOutputMirror(L, mirror);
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

    static void pushPlatformAccessibilityElementList(lua_State* L, std::span<const HaylenPlatformAccessibilityElement> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformAccessibilityElement(L, haylen::platform::AccessibilityClient::Element::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformAccessibilityOutputMirror(lua_State* L, const haylen::platform::AccessibilityClient::OutputMirror& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.enabled);
        lua_setfield(L, -2, "enabled");
        haylen::lua::Stack::push(L, value.label);
        lua_setfield(L, -2, "label");
    }

    static void pushPlatformAccessibilityUpdate(lua_State* L, const haylen::platform::AccessibilityClient::Update& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.output);
        lua_setfield(L, -2, "output");
        pushPlatformAccessibilityElementList(L, value.elements);
        lua_setfield(L, -2, "elements");
        pushU64List(L, value.removed);
        lua_setfield(L, -2, "removed");
        haylen::lua::Stack::push(L, value.replaces);
        lua_setfield(L, -2, "replaces");
        haylen::lua::Stack::push(L, value.focused);
        lua_setfield(L, -2, "focused");
    }

    static void pushU32List(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushU64List(lua_State* L, std::span<const uint64_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::platform
