// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4cc1e09a4da8b520003b5a13279aa7726f4b2c1740019e3a61c832eb68b437d6`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ui/ScriptedAccessibilityElementsProvider.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"
#include "haylen/ui/ComponentControlClient.hpp"
#include "haylen/ui/LayerClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.ComponentControl` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What makes the nodes of a kind of a plugin a control: the pointers, keys and navigation actions that reach them, the states that pick the styles of their parts and what screen readers read of them. The focus reaches a node of a kind whose description makes it focusable, the screen readers act on it through the focus as a keyboard does, and a press, a hover and the focus set their states by themselves.
class ComponentControlClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.ComponentControl";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"handlePointer", &handlePointer},
            {"handleKey", &handleKey},
            {"handleAction", &handleAction},
            {"getStates", &getStates},
            {"describe", &describe},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int handlePointer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentControlClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto event = readUiLayerPointer(L, 3);
            client.handlePointer(node, event);
            return 0;
        });
        // clang-format on
    }

    static int handleKey(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentControlClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto event = readUiLayerKey(L, 3, storage);
            const auto result = client.handleKey(node, event);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int handleAction(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentControlClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto event = readUiLayerAction(L, 3);
            const auto result = client.handleAction(node, event);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getStates(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentControlClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto result = client.getStates(node);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentControlClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto elements = readUiAccessibilityElementsObject(L, 3, storage);
            const auto result = client.describe(node, elements);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::AccessibilityElementsClient readUiAccessibilityElementsObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.AccessibilityElements", object)) {
            return haylen::ui::AccessibilityElementsClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedAccessibilityElementsProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::AccessibilityElementsClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.AccessibilityElements", true);
        return haylen::ui::AccessibilityElementsClient();
    }

    [[nodiscard]] static haylen::ui::LayerClient::Action readUiLayerAction(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LayerClient::Action result;
        lua_getfield(L, table, "action");
        if (!lua_isnil(L, -1)) {
            result.action = haylen::lua::Stack::read<haylen::ui::LayerClient::NavigationAction>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "down");
        if (!lua_isnil(L, -1)) {
            result.down = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "cancelled");
        if (!lua_isnil(L, -1)) {
            result.cancelled = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::LayerClient::Key readUiLayerKey(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LayerClient::Key result;
        lua_getfield(L, table, "key");
        if (!lua_isnil(L, -1)) {
            result.key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "down");
        if (!lua_isnil(L, -1)) {
            result.down = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "repeat");
        if (!lua_isnil(L, -1)) {
            result.repeat = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "modifiers");
        if (!lua_isnil(L, -1)) {
            result.modifiers = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "cancelled");
        if (!lua_isnil(L, -1)) {
            result.cancelled = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::ui::LayerClient::Pointer readUiLayerPointer(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::LayerClient::Pointer result;
        lua_getfield(L, table, "phase");
        if (!lua_isnil(L, -1)) {
            result.phase = haylen::lua::Stack::read<haylen::ui::LayerClient::PointerPhase>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "device");
        if (!lua_isnil(L, -1)) {
            result.device = haylen::lua::Stack::read<haylen::ui::LayerClient::PointerDevice>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scroll");
        if (!lua_isnil(L, -1)) {
            result.scroll = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ui
