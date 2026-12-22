// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `25cb6b3a3f28aa2c663ac66c514ade89703bff4805632f3a152c67151479d554`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.AccessibilityElements` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Where an accessibility provider adds the elements that screen readers read for what it draws, which the UI hands it for the duration of the call.
class AccessibilityElementsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.AccessibilityElements";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"add", &add},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::AccessibilityElementsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto element = readPlatformAccessibilityElement(L, 2, storage);
            client.add(element);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::AccessibilityClient::Element readPlatformAccessibilityElement(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AccessibilityClient::Element result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "parent");
        if (!lua_isnil(L, -1)) {
            result.parent = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "order");
        if (!lua_isnil(L, -1)) {
            result.order = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "bounds");
        if (!lua_isnil(L, -1)) {
            result.bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "offset");
        if (!lua_isnil(L, -1)) {
            result.offset = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "role");
        if (!lua_isnil(L, -1)) {
            result.role = haylen::lua::Stack::read<haylen::platform::AccessibilityClient::Role>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "roleDescription");
        if (!lua_isnil(L, -1)) {
            result.roleDescription = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "label");
        if (!lua_isnil(L, -1)) {
            result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "value");
        if (!lua_isnil(L, -1)) {
            result.value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "hint");
        if (!lua_isnil(L, -1)) {
            result.hint = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "states");
        if (!lua_isnil(L, -1)) {
            result.states = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "actions");
        if (!lua_isnil(L, -1)) {
            result.actions = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "live");
        if (!lua_isnil(L, -1)) {
            result.live = haylen::lua::Stack::read<haylen::platform::AccessibilityClient::Live>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "nativeView");
        if (!lua_isnil(L, -1)) {
            result.nativeView = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "graphemes");
        if (!lua_isnil(L, -1)) {
            result.graphemes = readU32List(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "wordStarts");
        if (!lua_isnil(L, -1)) {
            result.wordStarts = readU32List(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "lineStarts");
        if (!lua_isnil(L, -1)) {
            result.lineStarts = readU32List(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "selectionStart");
        if (!lua_isnil(L, -1)) {
            result.selectionStart = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "selectionEnd");
        if (!lua_isnil(L, -1)) {
            result.selectionEnd = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const uint32_t> readU32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::ui
