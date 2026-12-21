// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `65a88941a3b5fe820b40f8fa802d41058fa489db22f7125b5b57be5f5a70868a`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/NativeViewClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.NativeView` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One view of `haylen.platform.NativeViews`, which the engine drives on the frame thread. The one who made it lets it go once with `release`, which removes the view without reporting anything more, and no call reaches it after that.
class NativeViewClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.NativeView";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"update", &update},
            {"setParams", &setParams},
            {"pointer", &pointer},
            {"key", &key},
            {"text", &text},
            {"focus", &focus},
            {"blur", &blur},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto frame = readPlatformNativeViewFrame(L, 2, storage);
            client.update(frame);
            return 0;
        });
        // clang-format on
    }

    static int setParams(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto params = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.setParams(params);
            return 0;
        });
        // clang-format on
    }

    static int pointer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto pointer = readPlatformNativeViewPointer(L, 2);
            client.pointer(pointer);
            return 0;
        });
        // clang-format on
    }

    static int key(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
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
            const haylen::platform::NativeViewClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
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
            const haylen::platform::NativeViewClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto entry = haylen::lua::Stack::read<haylen::platform::NativeViewClient::FocusEntry>(L, 2);
            client.focus(entry);
            return 0;
        });
        // clang-format on
    }

    static int blur(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.blur();
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::NativeViewClient::Frame readPlatformNativeViewFrame(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewClient::Frame result;
        lua_getfield(L, table, "rect");
        if (!lua_isnil(L, -1)) {
            result.rect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "linear");
        if (!lua_isnil(L, -1)) {
            result.linear = haylen::lua::Stack::read<haylen::math::Vec4>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "translation");
        if (!lua_isnil(L, -1)) {
            result.translation = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "clip");
        if (!lua_isnil(L, -1)) {
            result.clip = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "radii");
        if (!lua_isnil(L, -1)) {
            result.radii = haylen::lua::Stack::read<haylen::math::Vec4>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "opacity");
        if (!lua_isnil(L, -1)) {
            result.opacity = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "visible");
        if (!lua_isnil(L, -1)) {
            result.visible = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "layer");
        if (!lua_isnil(L, -1)) {
            result.layer = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "touchRegions");
        if (!lua_isnil(L, -1)) {
            result.touchRegions = readRectList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "dragsHorizontally");
        if (!lua_isnil(L, -1)) {
            result.dragsHorizontally = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "dragsVertically");
        if (!lua_isnil(L, -1)) {
            result.dragsVertically = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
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

    [[nodiscard]] static std::span<const HaylenRect> readRectList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenRect> items = storage.makeItems<HaylenRect>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::platform
