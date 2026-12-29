// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2e6de196dff978a7a330345feb2ff2c46fa78042191193b7e49ffe397821a418`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.NativeOverlay` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One overlay of `haylen.platform.NativeViews`, a transparent surface that the platform stacks right over the native view of its layer and that the GPU device of the app draws the content of the GUI over that view into. The engine drives it on the frame thread, and the one who opened it lets it go once with `release`, after the GPU device let go of its surface.
class NativeOverlayClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.NativeOverlay";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"update", &update},
            {"getSurface", &getSurface},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeOverlayClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frame = readPlatformNativeOverlayFrame(L, 2);
            client.update(frame);
            return 0;
        });
        // clang-format on
    }

    static int getSurface(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeOverlayClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getSurface();
            pushPlatformGpuSurface(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeOverlayClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushPlatformGpuSurface(lua_State* L, const haylen::platform::GpuSurface& value) {
        lua_createtable(L, 0, 18);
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
        haylen::lua::Stack::push(L, value.transactions);
        lua_setfield(L, -2, "transactions");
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
        haylen::lua::Stack::push(L, value.pacingVm);
        lua_setfield(L, -2, "pacingVm");
        haylen::lua::Stack::push(L, value.pacingActivity);
        lua_setfield(L, -2, "pacingActivity");
        haylen::lua::Stack::push(L, value.refreshNanoseconds);
        lua_setfield(L, -2, "refreshNanoseconds");
    }

    [[nodiscard]] static haylen::platform::NativeOverlayClient::Frame readPlatformNativeOverlayFrame(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeOverlayClient::Frame result;
        haylen::lua::ContractValues::readField(L, table, "rect", [&] { result.rect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "layer", [&] { result.layer = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "visible", [&] { result.visible = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::platform
