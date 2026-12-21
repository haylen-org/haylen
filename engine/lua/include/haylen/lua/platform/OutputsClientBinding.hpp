// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `eb10a93f167d71e404112ef19c18142fb84855bde907aa6fb3f0dd220ce27491`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/GpuSurfaceKind.hpp"
#include "haylen/platform/OutputsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Outputs` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The outputs of the app on the displays that do not show its window, such as a monitor, a TV or a projector, each a surface that the GPU device of the app draws into. The runtime posts `outputChanged` to `haylen.platform.EventQueue` for an output whenever its report changes: once it shows with its surface, when the surface resizes, goes away or comes back, and once it ends. The runtime of a platform provides it where the platform shows an app on other displays.
class OutputsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Outputs";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"open", &open},
            {"close", &close},
            {"getReport", &getReport},
            {"prepareSurface", &prepareSurface},
            {"releaseSurface", &releaseSurface},
            {"setExternalDisplays", &setExternalDisplays},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::OutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto number = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto display = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto options = readPlatformOutputsOptions(L, 4, storage);
            const auto result = client.open(number, display, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::OutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto number = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.close(number);
            return 0;
        });
        // clang-format on
    }

    static int getReport(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::OutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto number = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getReport(number);
            pushPlatformOutputsReport(L, result);
            return 1;
        });
        // clang-format on
    }

    static int prepareSurface(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::OutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto number = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto native = readPlatformGpuSurface(L, 3, storage);
            const auto result = client.prepareSurface(number, native);
            pushPlatformGpuSurface(L, result);
            return 1;
        });
        // clang-format on
    }

    static int releaseSurface(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::OutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto number = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.releaseSurface(number);
            return 0;
        });
        // clang-format on
    }

    static int setExternalDisplays(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::OutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<bool>(L, 2);
            client.setExternalDisplays(value);
            return 0;
        });
        // clang-format on
    }

    static void pushPlatformGpuSurface(lua_State* L, const haylen::platform::GpuSurface& value) {
        lua_createtable(L, 0, 14);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.layer);
        lua_setfield(L, -2, "layer");
        haylen::lua::Stack::push(L, value.window);
        lua_setfield(L, -2, "window");
        haylen::lua::Stack::push(L, value.display);
        lua_setfield(L, -2, "display");
        haylen::lua::Stack::push(L, value.canvas);
        lua_setfield(L, -2, "canvas");
        haylen::lua::Stack::push(L, value.gl);
        lua_setfield(L, -2, "gl");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.windowWidth);
        lua_setfield(L, -2, "windowWidth");
        haylen::lua::Stack::push(L, value.windowHeight);
        lua_setfield(L, -2, "windowHeight");
        haylen::lua::Stack::push(L, value.sampleCount);
        lua_setfield(L, -2, "sampleCount");
        haylen::lua::Stack::push(L, value.vsync);
        lua_setfield(L, -2, "vsync");
        haylen::lua::Stack::push(L, value.transparent);
        lua_setfield(L, -2, "transparent");
        haylen::lua::Stack::push(L, value.detached);
        lua_setfield(L, -2, "detached");
    }

    static void pushPlatformOutputsReport(lua_State* L, const haylen::platform::OutputsClient::Report& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.ended);
        lua_setfield(L, -2, "ended");
        haylen::lua::Stack::push(L, value.ending);
        lua_setfield(L, -2, "ending");
        haylen::lua::Stack::push(L, value.reason);
        lua_setfield(L, -2, "reason");
        haylen::lua::Stack::push(L, value.shown);
        lua_setfield(L, -2, "shown");
        pushPlatformGpuSurface(L, value.surface);
        lua_setfield(L, -2, "surface");
        haylen::lua::Stack::push(L, value.scale);
        lua_setfield(L, -2, "scale");
        haylen::lua::Stack::push(L, value.placed);
        lua_setfield(L, -2, "placed");
    }

    [[nodiscard]] static haylen::platform::GpuSurface readPlatformGpuSurface(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GpuSurface result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::platform::GpuSurfaceKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "layer");
        if (!lua_isnil(L, -1)) {
            result.layer = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "window");
        if (!lua_isnil(L, -1)) {
            result.window = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "display");
        if (!lua_isnil(L, -1)) {
            result.display = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "canvas");
        if (!lua_isnil(L, -1)) {
            result.canvas = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "gl");
        if (!lua_isnil(L, -1)) {
            result.gl = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "windowWidth");
        if (!lua_isnil(L, -1)) {
            result.windowWidth = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "windowHeight");
        if (!lua_isnil(L, -1)) {
            result.windowHeight = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "sampleCount");
        if (!lua_isnil(L, -1)) {
            result.sampleCount = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "vsync");
        if (!lua_isnil(L, -1)) {
            result.vsync = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "transparent");
        if (!lua_isnil(L, -1)) {
            result.transparent = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "detached");
        if (!lua_isnil(L, -1)) {
            result.detached = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::OutputsClient::Options readPlatformOutputsOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::OutputsClient::Options result;
        lua_getfield(L, table, "fullscreen");
        if (!lua_isnil(L, -1)) {
            result.fullscreen = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "size");
        if (!lua_isnil(L, -1)) {
            result.size = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "title");
        if (!lua_isnil(L, -1)) {
            result.title = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "clearColor");
        if (!lua_isnil(L, -1)) {
            result.clearColor = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
