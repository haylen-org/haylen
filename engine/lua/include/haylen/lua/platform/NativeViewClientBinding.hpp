// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `863826c2f46a2a9183ce5bcf462b3fd73c0e5ba087727292296df9a756f2cd05`.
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
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/PointerDevice.hpp"
#include "haylen/platform/PointerPhase.hpp"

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
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::NativeViewClient::Frame readPlatformNativeViewFrame(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewClient::Frame result;
        haylen::lua::ContractValues::readField(L, table, "rect", [&] { result.rect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "linear", [&] { result.linear = haylen::lua::Stack::read<haylen::math::Vec4>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "translation", [&] { result.translation = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "clip", [&] { result.clip = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "radii", [&] { result.radii = haylen::lua::Stack::read<haylen::math::Vec4>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "opacity", [&] { result.opacity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "visible", [&] { result.visible = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "layer", [&] { result.layer = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "touchRegions", [&] { result.touchRegions = readRectList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "dragsHorizontally", [&] { result.dragsHorizontally = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "dragsVertically", [&] { result.dragsVertically = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::NativeViewClient::Key readPlatformNativeViewKey(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewClient::Key result;
        haylen::lua::ContractValues::readField(L, table, "key", [&] { result.key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "down", [&] { result.down = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "repeat", [&] { result.repeat = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "modifiers", [&] { result.modifiers = readPlatformNativeViewModifiers(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::NativeViewClient::Modifiers readPlatformNativeViewModifiers(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewClient::Modifiers result;
        haylen::lua::ContractValues::readField(L, table, "shift", [&] { result.shift = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "control", [&] { result.control = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "alt", [&] { result.alt = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "super", [&] { result.super = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::NativeViewClient::Pointer readPlatformNativeViewPointer(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewClient::Pointer result;
        haylen::lua::ContractValues::readField(L, table, "phase", [&] { result.phase = haylen::lua::Stack::read<haylen::platform::PointerPhase>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "device", [&] { result.device = haylen::lua::Stack::read<haylen::platform::PointerDevice>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "button", [&] { result.button = haylen::lua::Stack::read<haylen::platform::EventQueueClient::MouseButton>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "scroll", [&] { result.scroll = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "precise", [&] { result.precise = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "modifiers", [&] { result.modifiers = readPlatformNativeViewModifiers(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenRect> readRectList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenRect> items = storage.makeItems<HaylenRect>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1)); });
        }
        return items;
    }
};

} // namespace haylen::lua::platform
