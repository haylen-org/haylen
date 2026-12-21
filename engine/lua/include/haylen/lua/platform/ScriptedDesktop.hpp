// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bdbbdb24a05101231200d4505a7259afc11dd2a3346d44c4faff2885b0d1202b`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/DesktopProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Desktop` that a Lua table gives, calling the method of the table with the name of each function. The desktop of a platform where the app runs in a window that moves among other windows, as on Windows, macOS and Linux. The runtime of a platform provides it only where the platform has such a desktop.
class ScriptedDesktop final : public haylen::platform::DesktopProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDesktop() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Desktop";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void setWindowStyle(const haylen::platform::DesktopClient::Style& style) override {
        // clang-format off
        runMethod("setWindowStyle", [&](lua_State* L) {
            pushPlatformDesktopStyle(L, style);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setWindowBackground(haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("setWindowBackground", [&](lua_State* L) {
                haylen::lua::Stack::push(L, color);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setWindowFrame(haylen::math::Rect2D frame) override {
        // clang-format off
        runMethod("setWindowFrame", [&](lua_State* L) {
            haylen::lua::Stack::push(L, frame);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setMousePassthrough(haylen::platform::DesktopClient::Passthrough mode, std::span<const HaylenPlatformDesktopRegion> regions) override {
        // clang-format off
        runMethod("setMousePassthrough", [&](lua_State* L) {
            haylen::lua::Stack::push(L, mode);
            pushPlatformDesktopRegionList(L, regions);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void startWindowDrag() override {
        // clang-format off
        runMethod("startWindowDrag", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::platform::DesktopClient::Limits getWindowLimits() noexcept override {
        haylen::platform::DesktopClient::Limits result{};
        try {
            // clang-format off
            runMethod("getWindowLimits", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformDesktopLimits(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void watchWindow() noexcept override {
        try {
            // clang-format off
            runMethod("watchWindow", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void updateWindow() noexcept override {
        try {
            // clang-format off
            runMethod("updateWindow", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] haylen::platform::DesktopClient::NativeWindow getNativeWindow() noexcept override {
        haylen::platform::DesktopClient::NativeWindow result{};
        try {
            // clang-format off
            runMethod("getNativeWindow", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformDesktopNativeWindow(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void pushPlatformDesktopRegion(lua_State* L, const haylen::platform::DesktopClient::Region& value) {
        lua_createtable(L, 0, 1);
        pushVec2List(L, value.points);
        lua_setfield(L, -2, "points");
    }

    static void pushPlatformDesktopRegionList(lua_State* L, std::span<const HaylenPlatformDesktopRegion> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformDesktopRegion(L, haylen::platform::DesktopClient::Region::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformDesktopStyle(lua_State* L, const haylen::platform::DesktopClient::Style& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.transparent);
        lua_setfield(L, -2, "transparent");
        haylen::lua::Stack::push(L, value.resizable);
        lua_setfield(L, -2, "resizable");
        haylen::lua::Stack::push(L, value.decorated);
        lua_setfield(L, -2, "decorated");
        haylen::lua::Stack::push(L, value.alwaysOnTop);
        lua_setfield(L, -2, "alwaysOnTop");
        haylen::lua::Stack::push(L, value.shownInTaskbar);
        lua_setfield(L, -2, "shownInTaskbar");
    }

    static void pushVec2List(lua_State* L, std::span<const HaylenVec2> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::platform::DesktopClient::Limits readPlatformDesktopLimits(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DesktopClient::Limits result;
        lua_getfield(L, table, "placesWindows");
        if (!lua_isnil(L, -1)) {
            result.placesWindows = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "choosesLevels");
        if (!lua_isnil(L, -1)) {
            result.choosesLevels = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "listsEveryWindow");
        if (!lua_isnil(L, -1)) {
            result.listsEveryWindow = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::DesktopClient::NativeWindow readPlatformDesktopNativeWindow(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DesktopClient::NativeWindow result;
        lua_getfield(L, table, "handle");
        if (!lua_isnil(L, -1)) {
            result.handle = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "display");
        if (!lua_isnil(L, -1)) {
            result.display = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
