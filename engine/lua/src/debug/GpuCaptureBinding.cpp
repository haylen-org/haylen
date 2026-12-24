#include "debug/GpuCaptureBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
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
        const lua::Options fields(L, 1, {kCaptureFields, lua::Promise::kTieOptions});
        fields.read("frames", frames);
    }

    if (frames < 1) {
        throw std::invalid_argument("A GPU capture records at least 1 frame.");
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics::Device& graphics = engine.getGraphics();
    const lua::Promise promise(engine);
    const haylen::gpu::Device::CaptureSupport support = graphics.getCaptureSupport();
    if (support.tool == haylen::gpu::CaptureTool::None) {
        promise.reject({.code = "unsupported", .message = support.missing});
        promise.push(L);
        return 1;
    }

    if (graphics.isCapturing()) {
        promise.reject({.code = "busy", .message = "A GPU capture is already recording. Wait for it to end before capturing again."});
        promise.push(L);
        return 1;
    }

    promise.tie(L, 1, "debug.captureGpuAsync");
    promise.push(L);
    if (promise.isSettled()) {
        return 1;
    }

    const std::string_view tool = haylen::core::EnumNames<haylen::gpu::CaptureTool>::kNames[static_cast<std::size_t>(support.tool)].first;
    const int count = static_cast<int>(frames);
    try {
        // clang-format off
        engine.getService<haylen::debug::DebugPlugin>().captureGpu(count, [promise, tool, count](haylen::core::Result<std::filesystem::path> path) {
            if (!path.isOk()) {
                promise.rejectHandled(std::move(path).getFailure());
                return;
            }

            const std::u8string text = path.getValue().u8string();
            promise.resolve({{"path", std::string(text.begin(), text.end())}, {"tool", tool}, {"frames", count}});
        });
        // clang-format on
    } catch (const std::runtime_error& error) {
        promise.reject(haylen::core::Failure::from(error));
    }

    return 1;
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
