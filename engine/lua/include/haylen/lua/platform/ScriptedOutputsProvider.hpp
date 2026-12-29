// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fb70d24f35f6d9fed72a91c29144cb8d4a7723c568c51da95eadcae11e14bdc0`.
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
#include "haylen/platform/OutputsClient.hpp"
#include "haylen/platform/OutputsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Outputs` that a Lua table gives, calling the method of the table with the name of each function. The outputs of the app on the displays that do not show its window, such as a monitor, a TV or a projector, each a surface that the GPU device of the app draws into. The runtime posts `outputChanged` to `haylen.platform.EventQueue` for an output whenever its report changes: once it shows with its surface, when the surface resizes, goes away or comes back, and once it ends. The runtime of a platform provides it where the platform shows an app on other displays.
class ScriptedOutputsProvider final : public haylen::platform::OutputsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedOutputsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Outputs";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"open", "close", "getReport", "prepareSurface", "releaseSurface", "setExternalDisplays"});
    }

    [[nodiscard]] std::string_view open(std::uint32_t number, std::string_view display, const haylen::platform::OutputsClient::Options& options) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            haylen::lua::Stack::push(L, number);
            haylen::lua::Stack::push(L, display);
            pushPlatformOutputsOptions(L, options);
            callMethod(L, 3, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    void close(std::uint32_t number) noexcept override {
        try {
            // clang-format off
            runMethod("close", [&](lua_State* L) {
                haylen::lua::Stack::push(L, number);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] haylen::platform::OutputsClient::Report getReport(std::uint32_t number) noexcept override {
        results.clear();
        haylen::platform::OutputsClient::Report result{};
        try {
            // clang-format off
            runMethod("getReport", [&](lua_State* L) {
                haylen::lua::Stack::push(L, number);
                callMethod(L, 1, 1);
                result = readPlatformOutputsReport(L, -1, results);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::platform::GpuSurface prepareSurface(std::uint32_t number, const haylen::platform::GpuSurface& native) override {
        results.clear();
        haylen::platform::GpuSurface result{};
        // clang-format off
        runMethod("prepareSurface", [&](lua_State* L) {
            haylen::lua::Stack::push(L, number);
            pushPlatformGpuSurface(L, native);
            callMethod(L, 2, 1);
            result = readPlatformGpuSurface(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void releaseSurface(std::uint32_t number) noexcept override {
        try {
            // clang-format off
            runMethod("releaseSurface", [&](lua_State* L) {
                haylen::lua::Stack::push(L, number);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setExternalDisplays(bool value) noexcept override {
        try {
            // clang-format off
            runMethod("setExternalDisplays", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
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

    static void pushPlatformOutputsOptions(lua_State* L, const haylen::platform::OutputsClient::Options& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.fullscreen);
        lua_setfield(L, -2, "fullscreen");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.title);
        lua_setfield(L, -2, "title");
        haylen::lua::Stack::push(L, value.clearColor);
        lua_setfield(L, -2, "clearColor");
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

    [[nodiscard]] static haylen::platform::OutputsClient::Report readPlatformOutputsReport(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::OutputsClient::Report result;
        haylen::lua::ContractValues::readField(L, table, "ended", [&] { result.ended = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "ending", [&] { result.ending = haylen::lua::Stack::read<haylen::platform::OutputsClient::Ending>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reason", [&] { result.reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "shown", [&] { result.shown = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "surface", [&] { result.surface = readPlatformGpuSurface(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "pixelDensity", [&] { result.pixelDensity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "placed", [&] { result.placed = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
