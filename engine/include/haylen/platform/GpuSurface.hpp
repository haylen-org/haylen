// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `35ae01a4cf92795452a43dccf60a3fe1d417ddaef60f070f6e5eee7360bae80a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/GpuSurfaceKind.hpp"

namespace haylen::platform {

// A surface that the GPU device of the app draws into, with the size of its drawable and of the window that shows it in pixels. The window is larger while the app caps its pixel density.
struct GpuSurface {
    GpuSurfaceKind kind{};
    std::uint64_t layer{};
    std::uint64_t window{};
    std::uint64_t display{};
    std::string_view canvas{};
    std::uint64_t gl{};
    std::int32_t width{};
    std::int32_t height{};
    std::int32_t windowWidth{};
    std::int32_t windowHeight{};
    std::int32_t sampleCount{};
    bool vsync{};
    bool transparent{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenPlatformGpuSurface toC(const GpuSurface& value) noexcept {
        HaylenPlatformGpuSurface result{};
        result.header.type = HAYLEN_PLATFORM_GPU_SURFACE_TYPE;
        result.header.next = value.next;
        result.kind = static_cast<std::uint32_t>(value.kind);
        result.layer = value.layer;
        result.window = value.window;
        result.display = value.display;
        result.canvas = core::ContractValues::toC(value.canvas);
        result.gl = value.gl;
        result.width = value.width;
        result.height = value.height;
        result.windowWidth = value.windowWidth;
        result.windowHeight = value.windowHeight;
        result.sampleCount = value.sampleCount;
        result.vsync = value.vsync;
        result.transparent = value.transparent;
        return result;
    }
    [[nodiscard]] static GpuSurface fromC(const HaylenPlatformGpuSurface& value) noexcept {
        GpuSurface result;
        result.kind = static_cast<GpuSurfaceKind>(value.kind);
        result.layer = value.layer;
        result.window = value.window;
        result.display = value.display;
        result.canvas = core::ContractValues::fromC(value.canvas);
        result.gl = value.gl;
        result.width = value.width;
        result.height = value.height;
        result.windowWidth = value.windowWidth;
        result.windowHeight = value.windowHeight;
        result.sampleCount = value.sampleCount;
        result.vsync = value.vsync;
        result.transparent = value.transparent;
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::platform
