// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `50531e08a7a0f554df5a6807bc3b38e7208212de420be356fc19b4baea4bf96a`.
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
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AccessibilityClient::Element result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "parent", [&] { result.parent = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "order", [&] { result.order = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bounds", [&] { result.bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "offset", [&] { result.offset = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "role", [&] { result.role = haylen::lua::Stack::read<haylen::platform::AccessibilityClient::Role>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "roleDescription", [&] { result.roleDescription = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "label", [&] { result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "hint", [&] { result.hint = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "longPressName", [&] { result.longPressName = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "states", [&] { result.states = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "actions", [&] { result.actions = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "live", [&] { result.live = haylen::lua::Stack::read<haylen::platform::AccessibilityClient::Live>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "nativeView", [&] { result.nativeView = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "graphemes", [&] { result.graphemes = readU32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "wordStarts", [&] { result.wordStarts = readU32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "lineStarts", [&] { result.lineStarts = readU32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "selectionStart", [&] { result.selectionStart = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "selectionEnd", [&] { result.selectionEnd = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "itemCount", [&] { result.itemCount = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "itemPlace", [&] { result.itemPlace = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "itemsShown", [&] { result.itemsShown = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "scrollPosition", [&] { result.scrollPosition = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "scrollShown", [&] { result.scrollShown = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformAccessibilityElement> readPlatformAccessibilityElementList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformAccessibilityElement> items = storage.makeItems<HaylenPlatformAccessibilityElement>(count);
        const std::span<haylen::platform::AccessibilityClient::Element> values = storage.makeItems<haylen::platform::AccessibilityClient::Element>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformAccessibilityElement(L, -1, storage); });
            items[position] = haylen::platform::AccessibilityClient::Element::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::AccessibilityClient::OutputMirror readPlatformAccessibilityOutputMirror(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AccessibilityClient::OutputMirror result;
        haylen::lua::ContractValues::readField(L, table, "enabled", [&] { result.enabled = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "label", [&] { result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::platform::AccessibilityClient::Update readPlatformAccessibilityUpdate(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AccessibilityClient::Update result;
        haylen::lua::ContractValues::readField(L, table, "output", [&] { result.output = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "elements", [&] { result.elements = readPlatformAccessibilityElementList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "removed", [&] { result.removed = readU64List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "replaces", [&] { result.replaces = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "focused", [&] { result.focused = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const uint32_t> readU32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        }
        return items;
    }

    [[nodiscard]] static std::span<const uint64_t> readU64List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint64_t> items = storage.makeItems<uint64_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        }
        return items;
    }
};

} // namespace haylen::lua::platform
