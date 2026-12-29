// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `eaa45d9e8fe439de5f4067ed62288cdd71eb340bccc6bbabf4174f3eb58d676a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/SurfaceKind.hpp"

namespace haylen::platform {

// A surface that the GPU device of the app draws into, with the size of its drawable and of the window that shows it in pixels. The window is larger while the app caps its pixel density.
struct GpuSurface {
    static constexpr std::uint64_t kType = HAYLEN_PLATFORM_GPU_SURFACE_TYPE;
    static constexpr std::string_view kTypeName = "haylen.platform.GpuSurface";

    haylen::gpu::SurfaceKind kind{};
    std::uint64_t layer{};
    std::uint64_t window{};
    std::uint64_t display{};
    std::string_view canvas{};
    std::uint64_t gl{};
    std::uint64_t transactions{};
    std::int32_t width{};
    std::int32_t height{};
    std::int32_t windowWidth{};
    std::int32_t windowHeight{};
    std::int32_t sampleCount{};
    bool vsync{};
    bool transparent{};
    bool detached{};
    std::uint64_t pacingVm{};
    std::uint64_t pacingActivity{};
    std::uint64_t refreshNanoseconds{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPlatformGpuSurface toC(const GpuSurface& value) noexcept {
        HaylenPlatformGpuSurface result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.kind = static_cast<std::uint32_t>(value.kind);
        result.layer = value.layer;
        result.window = value.window;
        result.display = value.display;
        result.canvas = haylen::core::ContractValues::toC(value.canvas);
        result.gl = value.gl;
        result.transactions = value.transactions;
        result.width = value.width;
        result.height = value.height;
        result.windowWidth = value.windowWidth;
        result.windowHeight = value.windowHeight;
        result.sampleCount = value.sampleCount;
        result.vsync = value.vsync;
        result.transparent = value.transparent;
        result.detached = value.detached;
        result.pacingVm = value.pacingVm;
        result.pacingActivity = value.pacingActivity;
        result.refreshNanoseconds = value.refreshNanoseconds;
        return result;
    }
    [[nodiscard]] static GpuSurface fromC(const HaylenPlatformGpuSurface& value) noexcept {
        GpuSurface result;
        result.kind = static_cast<haylen::gpu::SurfaceKind>(value.kind);
        result.layer = value.layer;
        result.window = value.window;
        result.display = value.display;
        result.canvas = haylen::core::ContractValues::fromC(value.canvas);
        result.gl = value.gl;
        result.transactions = value.transactions;
        result.width = value.width;
        result.height = value.height;
        result.windowWidth = value.windowWidth;
        result.windowHeight = value.windowHeight;
        result.sampleCount = value.sampleCount;
        result.vsync = value.vsync;
        result.transparent = value.transparent;
        result.detached = value.detached;
        result.pacingVm = value.pacingVm;
        result.pacingActivity = value.pacingActivity;
        result.refreshNanoseconds = value.refreshNanoseconds;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::platform
