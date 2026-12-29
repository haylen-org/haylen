// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4584059dea89905a82b5e66869a8639c10d65fb623d88e0262a08deeac1f7b3c`.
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
};

} // namespace haylen::lua::ui
