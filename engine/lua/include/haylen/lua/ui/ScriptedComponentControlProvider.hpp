// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `92003cfdda5f48841ea7e672f9b0ffafaf955e19606e4a3e6c525a8cdbb654cf`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"
#include "haylen/ui/ComponentControlProvider.hpp"
#include "haylen/ui/LayerClient.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.ComponentControl` that a Lua table gives, calling the method of the table with the name of each function. What makes the nodes of a kind of a plugin a control: the pointers, keys and navigation actions that reach them, the states that pick the styles of their parts and what screen readers read of them. The focus reaches a node of a kind whose description makes it focusable, the screen readers act on it through the focus as a keyboard does, and a press, a hover and the focus set their states by themselves.
class ScriptedComponentControlProvider final : public haylen::ui::ComponentControlProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedComponentControlProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.ComponentControl";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void handlePointer(HaylenInstance node, const haylen::ui::LayerClient::Pointer& event) override {
        // clang-format off
        const bool given = tryMethod("handlePointer", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            pushUiLayerPointer(L, event);
            callMethod(L, 2, 0);
        });
        // clang-format on
        if (!given) {
            haylen::ui::ComponentControlProvider::handlePointer(node, event);
        }
    }

    [[nodiscard]] bool handleKey(HaylenInstance node, const haylen::ui::LayerClient::Key& event) override {
        bool result{};
        // clang-format off
        const bool given = tryMethod("handleKey", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            pushUiLayerKey(L, event);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::ui::ComponentControlProvider::handleKey(node, event);
        }
        return result;
    }

    [[nodiscard]] bool handleAction(HaylenInstance node, const haylen::ui::LayerClient::Action& event) override {
        bool result{};
        // clang-format off
        const bool given = tryMethod("handleAction", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            pushUiLayerAction(L, event);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::ui::ComponentControlProvider::handleAction(node, event);
        }
        return result;
    }

    [[nodiscard]] std::uint32_t getStates(HaylenInstance node) override {
        std::uint32_t result{};
        // clang-format off
        const bool given = tryMethod("getStates", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::ui::ComponentControlProvider::getStates(node);
        }
        return result;
    }

    [[nodiscard]] bool describe(HaylenInstance node, haylen::ui::AccessibilityElementsClient elements) override {
        haylen::lua::ContractValues::Lent lent;
        bool result{};
        // clang-format off
        const bool given = tryMethod("describe", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            haylen::lua::ContractValues::pushObject(L, elements.getObject(), "haylen.ui.AccessibilityElements", &lent);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::ui::ComponentControlProvider::describe(node, elements);
        }
        return result;
    }

  private:
    static void pushPlatformEventQueuePen(lua_State* L, const haylen::platform::EventQueueClient::Pen& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.pressure);
        lua_setfield(L, -2, "pressure");
        haylen::lua::Stack::push(L, value.tilt);
        lua_setfield(L, -2, "tilt");
        haylen::lua::Stack::push(L, value.rotation);
        lua_setfield(L, -2, "rotation");
    }

    static void pushUiLayerAction(lua_State* L, const haylen::ui::LayerClient::Action& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.action);
        lua_setfield(L, -2, "action");
        haylen::lua::Stack::push(L, value.down);
        lua_setfield(L, -2, "down");
        haylen::lua::Stack::push(L, value.cancelled);
        lua_setfield(L, -2, "cancelled");
    }

    static void pushUiLayerKey(lua_State* L, const haylen::ui::LayerClient::Key& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.key);
        lua_setfield(L, -2, "key");
        haylen::lua::Stack::push(L, value.down);
        lua_setfield(L, -2, "down");
        haylen::lua::Stack::push(L, value.repeat);
        lua_setfield(L, -2, "repeat");
        haylen::lua::Stack::push(L, value.modifiers);
        lua_setfield(L, -2, "modifiers");
        haylen::lua::Stack::push(L, value.cancelled);
        lua_setfield(L, -2, "cancelled");
    }

    static void pushUiLayerPointer(lua_State* L, const haylen::ui::LayerClient::Pointer& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.phase);
        lua_setfield(L, -2, "phase");
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.device);
        lua_setfield(L, -2, "device");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.scroll);
        lua_setfield(L, -2, "scroll");
        haylen::lua::Stack::push(L, value.hovering);
        lua_setfield(L, -2, "hovering");
        pushPlatformEventQueuePen(L, value.pen);
        lua_setfield(L, -2, "pen");
    }
};

} // namespace haylen::lua::ui
