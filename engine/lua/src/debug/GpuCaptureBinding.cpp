#include "debug/GpuCaptureBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::debug {

int GpuCaptureBinding::gpuCaptureTool(lua_State* L) {
    const haylen::gpu::CaptureTool tool = lua::Runtime::getEngine(L).getGraphics().getCaptureSupport().tool;
    lua::Stack::push(L, haylen::core::EnumNames<haylen::gpu::CaptureTool>::kNames[static_cast<std::size_t>(tool)].first);
    return 1;
}

// Captures with `captureGpuAsync({frames, owner, cancel})`, resolving with `{path, tool, frames}` once the last frame was submitted. A device without a capture tool and a capture that records already reject at once, and a tool that fails rejects once the capture ends. The owner and the cancellation give the call up while the capture records to its end, since a capture tool cannot stop halfway.
int GpuCaptureBinding::captureGpuAsync(lua_State* L) {
    lua_Integer frames = 1;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kCaptureFields, lua::Promise::kTieOptions});
        if (lua_getfield(L, 1, "frames") != LUA_TNIL) {
            frames = luaL_checkinteger(L, -1);
        }

        lua_pop(L, 1);
    }

    if (frames < 1) {
        throw std::invalid_argument("A GPU capture records at least 1 frame.");
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics::Device& graphics = engine.getGraphics();
    const lua::Promise promise(engine);
    const haylen::gpu::Device::CaptureSupport support = graphics.getCaptureSupport();
    if (support.tool == haylen::gpu::CaptureTool::None) {
        reject(L, promise, "unsupported", support.missing, false);
        promise.push(L);
        return 1;
    }

    if (graphics.isCapturing()) {
        reject(L, promise, "busy", "A GPU capture is already recording. Wait for it to end before capturing again.", false);
        promise.push(L);
        return 1;
    }

    lua_State* main = lua::Runtime::getMainThread(L);
    const std::string_view tool = haylen::core::EnumNames<haylen::gpu::CaptureTool>::kNames[static_cast<std::size_t>(support.tool)].first;
    const int count = static_cast<int>(frames);
    std::optional<std::string> refusal;
    try {
        // clang-format off
        engine.getService<haylen::debug::DebugPlugin>().captureGpu(count, [promise, main, tool, count](std::optional<std::filesystem::path> path, const std::string& error) {
            if (!path) {
                reject(main, promise, "failed", error, true);
                return;
            }

            const std::u8string text = path->u8string();
            promise.resolve({{"path", std::string(text.begin(), text.end())}, {"tool", tool}, {"frames", count}});
        });
        // clang-format on
    } catch (const std::runtime_error& error) {
        refusal = error.what();
    }

    if (refusal) {
        reject(L, promise, "failed", *refusal, false);
    }

    promise.tie(L, 1, "debug.captureGpuAsync");
    promise.push(L);
    return 1;
}

void GpuCaptureBinding::reject(lua_State* L, const lua::Promise& promise, std::string_view code, const std::string& message, bool handled) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, message);
    lua_setfield(L, -2, "message");
    lua::Stack::push(L, code);
    lua_setfield(L, -2, "code");

    if (handled) {
        promise.rejectHandledFailure(L);
        return;
    }

    promise.rejectFailure(L);
}

void GpuCaptureBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"gpuCaptureTool", &lua::Binding::native<&gpuCaptureTool>},
        {"captureGpuAsync", &lua::Binding::native<&captureGpuAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::debug
