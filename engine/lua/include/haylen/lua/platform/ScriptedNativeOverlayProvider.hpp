// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c277a924b7df8dd6ee22a20245a9c342441a05caea50fb36ade0617e271c60f4`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/gpu/SurfaceKind.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeOverlayProvider.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.NativeOverlay` that a Lua table gives, calling the method of the table with the name of each function. One overlay of `haylen.platform.NativeViews`, a transparent surface that the platform stacks right over the native view of its layer and that the GPU device of the app draws the content of the GUI over that view into. The engine drives it on the frame thread, and the one who opened it lets it go once with `release`, after the GPU device let go of its surface.
class ScriptedNativeOverlayProvider final : public haylen::platform::NativeOverlayProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNativeOverlayProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.NativeOverlay";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"update", "getSurface"});
    }

    void update(const haylen::platform::NativeOverlayClient::Frame& frame) override {
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            pushPlatformNativeOverlayFrame(L, frame);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::platform::GpuSurface getSurface() noexcept override {
        results.clear();
        haylen::platform::GpuSurface result{};
        try {
            // clang-format off
            runMethod("getSurface", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformGpuSurface(L, -1, results);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                static_cast<void>(tryMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                }));
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }

  private:
    static void pushPlatformNativeOverlayFrame(lua_State* L, const haylen::platform::NativeOverlayClient::Frame& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.rect);
        lua_setfield(L, -2, "rect");
        haylen::lua::Stack::push(L, value.layer);
        lua_setfield(L, -2, "layer");
        haylen::lua::Stack::push(L, value.visible);
        lua_setfield(L, -2, "visible");
    }

    [[nodiscard]] static haylen::platform::GpuSurface readPlatformGpuSurface(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GpuSurface result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::gpu::SurfaceKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "layer", [&] { result.layer = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "window", [&] { result.window = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "display", [&] { result.display = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "canvas", [&] { result.canvas = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "gl", [&] { result.gl = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "transactions", [&] { result.transactions = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "width", [&] { result.width = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "height", [&] { result.height = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "windowWidth", [&] { result.windowWidth = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "windowHeight", [&] { result.windowHeight = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "sampleCount", [&] { result.sampleCount = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "vsync", [&] { result.vsync = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "transparent", [&] { result.transparent = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "detached", [&] { result.detached = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pacingVm", [&] { result.pacingVm = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pacingActivity", [&] { result.pacingActivity = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "refreshNanoseconds", [&] { result.refreshNanoseconds = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
