// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3bf59b58079e674abdf5251c9d253b23b6b7b50167eea08c89eae11f2160e17f`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewContentClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.NativeViewContent` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The content of one native view that a `haylen.platform.NativeViewMaker` made, which the platform drives on the frame thread and lets go once with `release`, after which no call reaches it.
class NativeViewContentClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.NativeViewContent";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 10> methods{{
            {"getWindow", &getWindow},
            {"getAccessible", &getAccessible},
            {"setParams", &setParams},
            {"setVisible", &setVisible},
            {"pointer", &pointer},
            {"key", &key},
            {"text", &text},
            {"focus", &focus},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getWindow(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getWindow();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getAccessible(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getAccessible();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setParams(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto params = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.setParams(params);
            return 0;
        });
        // clang-format on
    }

    static int setVisible(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto visible = haylen::lua::Stack::read<bool>(L, 2);
            client.setVisible(visible);
            return 0;
        });
        // clang-format on
    }

    static int pointer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto pointer = readPlatformNativeViewPointer(L, 2);
            client.pointer(pointer);
            return 0;
        });
        // clang-format on
    }

    static int key(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = readPlatformNativeViewKey(L, 2, storage);
            client.key(key);
            return 0;
        });
        // clang-format on
    }

    static int text(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.text(text);
            return 0;
        });
        // clang-format on
    }

    static int focus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto entry = haylen::lua::Stack::read<haylen::platform::NativeViewClient::FocusEntry>(L, 2);
            client.focus(entry);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewContentClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::NativeViewClient::Key readPlatformNativeViewKey(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewClient::Key result;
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
            result.modifiers = readPlatformNativeViewModifiers(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::NativeViewClient::Modifiers readPlatformNativeViewModifiers(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewClient::Modifiers result;
        lua_getfield(L, table, "shift");
        if (!lua_isnil(L, -1)) {
            result.shift = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "control");
        if (!lua_isnil(L, -1)) {
            result.control = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "alt");
        if (!lua_isnil(L, -1)) {
            result.alt = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "super");
        if (!lua_isnil(L, -1)) {
            result.super = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::NativeViewClient::Pointer readPlatformNativeViewPointer(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewClient::Pointer result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::platform::NativeViewClient::PointerKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "device");
        if (!lua_isnil(L, -1)) {
            result.device = haylen::lua::Stack::read<haylen::platform::NativeViewClient::PointerDevice>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "button");
        if (!lua_isnil(L, -1)) {
            result.button = haylen::lua::Stack::read<haylen::platform::NativeViewClient::PointerButton>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scroll");
        if (!lua_isnil(L, -1)) {
            result.scroll = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "precise");
        if (!lua_isnil(L, -1)) {
            result.precise = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "modifiers");
        if (!lua_isnil(L, -1)) {
            result.modifiers = readPlatformNativeViewModifiers(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
