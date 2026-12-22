// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a163c385a740a264e4db510d968ceba4c56bfe6acd83d1d34208ffd78c46047f`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ui/ScriptedPainterProvider.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.Layer` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A layer of a plugin in the layer stack of the UI, which draws above or below the GUIs of the app by its order and hears the input that the layers above it leave, such as the GUI of a tool that a plugin draws itself. The first layer that takes an event ends its way down, and a layer that takes a press keeps every later event of that pointer, key or action until it is released.
class LayerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Layer";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"hitTest", &hitTest},
            {"handlePointer", &handlePointer},
            {"handleKey", &handleKey},
            {"handleAction", &handleAction},
            {"draw", &draw},
            {"isAnimating", &isAnimating},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int hitTest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LayerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto point = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            const auto result = client.hitTest(point);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int handlePointer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LayerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto event = readUiLayerPointer(L, 2);
            const auto result = client.handlePointer(event);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int handleKey(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LayerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto event = readUiLayerKey(L, 2, storage);
            const auto result = client.handleKey(event);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int handleAction(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LayerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto event = readUiLayerAction(L, 2);
            const auto result = client.handleAction(event);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int draw(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LayerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto painter = readUiPainterObject(L, 2, storage);
            client.draw(painter);
            return 0;
        });
        // clang-format on
    }

    static int isAnimating(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LayerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isAnimating();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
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

    [[nodiscard]] static haylen::ui::PainterClient readUiPainterObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.Painter", object)) {
            return haylen::ui::PainterClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedPainterProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::PainterClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.Painter", true);
        return haylen::ui::PainterClient();
    }
};

} // namespace haylen::lua::ui
