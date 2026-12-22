// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `28bc7da2b256824db46724fabe979db8ee95cfb5c96e04c85f1a0ba212022e62`.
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
#include "haylen/platform/DesktopClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Desktop` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The desktop of a platform where the app runs in a window that moves among other windows, as on Windows, macOS and Linux. The runtime of a platform provides it only where the platform has such a desktop.
class DesktopClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Desktop";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"setWindowStyle", &setWindowStyle},
            {"setWindowBackground", &setWindowBackground},
            {"setWindowFrame", &setWindowFrame},
            {"setMousePassthrough", &setMousePassthrough},
            {"startWindowDrag", &startWindowDrag},
            {"getWindowLimits", &getWindowLimits},
            {"watchWindow", &watchWindow},
            {"updateWindow", &updateWindow},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int setWindowStyle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DesktopClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto style = readPlatformDesktopStyle(L, 2);
            client.setWindowStyle(style);
            return 0;
        });
        // clang-format on
    }

    static int setWindowBackground(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DesktopClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 2);
            client.setWindowBackground(color);
            return 0;
        });
        // clang-format on
    }

    static int setWindowFrame(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DesktopClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frame = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 2);
            client.setWindowFrame(frame);
            return 0;
        });
        // clang-format on
    }

    static int setMousePassthrough(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DesktopClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto mode = haylen::lua::Stack::read<haylen::platform::DesktopClient::Passthrough>(L, 2);
            const auto regions = readPlatformDesktopRegionList(L, 3, storage);
            client.setMousePassthrough(mode, regions);
            return 0;
        });
        // clang-format on
    }

    static int startWindowDrag(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DesktopClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.startWindowDrag();
            return 0;
        });
        // clang-format on
    }

    static int getWindowLimits(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DesktopClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getWindowLimits();
            pushPlatformDesktopLimits(L, result);
            return 1;
        });
        // clang-format on
    }

    static int watchWindow(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DesktopClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.watchWindow();
            return 0;
        });
        // clang-format on
    }

    static int updateWindow(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DesktopClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.updateWindow();
            return 0;
        });
        // clang-format on
    }

    static void pushPlatformDesktopLimits(lua_State* L, const haylen::platform::DesktopClient::Limits& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.placesWindows);
        lua_setfield(L, -2, "placesWindows");
        haylen::lua::Stack::push(L, value.choosesLevels);
        lua_setfield(L, -2, "choosesLevels");
        haylen::lua::Stack::push(L, value.listsEveryWindow);
        lua_setfield(L, -2, "listsEveryWindow");
    }

    [[nodiscard]] static haylen::platform::DesktopClient::Region readPlatformDesktopRegion(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DesktopClient::Region result;
        lua_getfield(L, table, "points");
        if (!lua_isnil(L, -1)) {
            result.points = readVec2List(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformDesktopRegion> readPlatformDesktopRegionList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformDesktopRegion> items = storage.makeItems<HaylenPlatformDesktopRegion>(count);
        const std::span<haylen::platform::DesktopClient::Region> values = storage.makeItems<haylen::platform::DesktopClient::Region>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readPlatformDesktopRegion(L, -1, storage);
            items[position] = haylen::platform::DesktopClient::Region::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::DesktopClient::Style readPlatformDesktopStyle(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DesktopClient::Style result;
        lua_getfield(L, table, "transparent");
        if (!lua_isnil(L, -1)) {
            result.transparent = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "resizable");
        if (!lua_isnil(L, -1)) {
            result.resizable = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "decorated");
        if (!lua_isnil(L, -1)) {
            result.decorated = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "alwaysOnTop");
        if (!lua_isnil(L, -1)) {
            result.alwaysOnTop = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "shownInTaskbar");
        if (!lua_isnil(L, -1)) {
            result.shownInTaskbar = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenVec2> readVec2List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec2> items = storage.makeItems<HaylenVec2>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec2>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::platform
