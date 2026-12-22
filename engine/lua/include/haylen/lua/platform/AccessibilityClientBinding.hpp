// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `776c68a910b200f00c2c3451e37e3a34e7a116efd5cfc73dff581c4fe2e9d6b4`.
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

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Accessibility` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The screen reader of the platform, which reads the tree of accessible elements of the interface of the app and says its announcements. The engine hands the platform the elements that changed since the last update, each known by an id that stays the same while it lives, and the platform reports the actions of the reader to the engine.
class AccessibilityClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Accessibility";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"isWanted", &isWanted},
            {"update", &update},
            {"announce", &announce},
            {"setOutputMirror", &setOutputMirror},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int isWanted(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AccessibilityClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto output = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.isWanted(output);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AccessibilityClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto update = readPlatformAccessibilityUpdate(L, 2, storage);
            client.update(update);
            return 0;
        });
        // clang-format on
    }

    static int announce(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AccessibilityClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto live = haylen::lua::Stack::read<haylen::platform::AccessibilityClient::Live>(L, 3);
            client.announce(text, live);
            return 0;
        });
        // clang-format on
    }

    static int setOutputMirror(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AccessibilityClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto mirror = readPlatformAccessibilityOutputMirror(L, 2, storage);
            client.setOutputMirror(mirror);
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

    [[nodiscard]] static std::span<const HaylenPlatformAccessibilityElement> readPlatformAccessibilityElementList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformAccessibilityElement> items = storage.makeItems<HaylenPlatformAccessibilityElement>(count);
        const std::span<haylen::platform::AccessibilityClient::Element> values = storage.makeItems<haylen::platform::AccessibilityClient::Element>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readPlatformAccessibilityElement(L, -1, storage);
            items[position] = haylen::platform::AccessibilityClient::Element::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::AccessibilityClient::OutputMirror readPlatformAccessibilityOutputMirror(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AccessibilityClient::OutputMirror result;
        lua_getfield(L, table, "enabled");
        if (!lua_isnil(L, -1)) {
            result.enabled = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "label");
        if (!lua_isnil(L, -1)) {
            result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::AccessibilityClient::Update readPlatformAccessibilityUpdate(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AccessibilityClient::Update result;
        lua_getfield(L, table, "output");
        if (!lua_isnil(L, -1)) {
            result.output = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "elements");
        if (!lua_isnil(L, -1)) {
            result.elements = readPlatformAccessibilityElementList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "removed");
        if (!lua_isnil(L, -1)) {
            result.removed = readU64List(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "replaces");
        if (!lua_isnil(L, -1)) {
            result.replaces = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "focused");
        if (!lua_isnil(L, -1)) {
            result.focused = haylen::lua::Stack::read<std::uint64_t>(L, -1);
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

    [[nodiscard]] static std::span<const uint64_t> readU64List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint64_t> items = storage.makeItems<uint64_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::platform
