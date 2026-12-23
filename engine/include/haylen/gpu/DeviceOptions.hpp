#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/DeviceRequest.hpp"
#include "haylen/gpu/PipelineFile.hpp"

namespace haylen::gpu {

// How a GPU device starts, which every device reads when it is created.
struct DeviceOptions {
    // Which adapter the device draws with: the most powerful GPU, the GPU that uses the least power, such as the integrated GPU of a laptop that has two, or the software rasterizer of its graphics API, such as WARP on Direct3D, which draws where no GPU does and the same pixels on every machine. A device whose API does not tell its GPUs apart or has no software rasterizer takes the adapter that its system gives it.
    enum class Adapter : std::uint8_t {
        HighPerformance,
        LowPower,
        Software,
    };

    // Whether the device turns on the validation of its graphics API and the labels of its objects, which Debug builds and tests do.
    bool validation = false;

    Adapter adapter = Adapter::HighPerformance;

    // Whether the swapchains of the device hold extended range, whose pixels are half floats of `Rgba16Float` that hold the colors of sRGB with its curve continued past 1, where 1 is the white of standard content, so everything drawn in standard range looks the same and a display of high dynamic range shows the light above that white. A device that makes no swapchain of extended range on its system makes standard ones, as `Device::getDynamicRange` tells.
    bool extendedRange = false;

    // Whether the swapchains of the device show the colors of Display P3, whose red and green reach further than those of sRGB, with the curve of sRGB. A swapchain of standard range then takes encoded colors of Display P3, and one of extended range already holds them as colors of sRGB below 0 and above 1. A device whose system shows no Display P3 makes swapchains of sRGB, as `Device::getGamut` tells.
    bool displayP3 = false;

    // Whether the device draws the sessions of the XR device of the system. The WebGPU device asks it of the adapter of the browser, so a session of WebXR draws through the binding of WebXR and WebGPU, and on Windows, Linux and Android the OpenXR runtime of the system hands the device its request when the app turns on `xr.openXr`. The devices of Apple platforms draw every session that the runtime of their platform opens.
    bool xrCompatible = false;

    // Where the device keeps the pipelines that its driver compiled for the next run of the app, or nothing for a device that starts without them and keeps none, as on a page, whose browser keeps them itself.
    std::optional<PipelineFile::Location> pipelineCache{};

    // What the owners that draw with the device ask of it before it exists, such as the XR runtime of the system and the plugins of `gpu::DeviceRequests`, in the order the platform gathered them.
    std::vector<std::shared_ptr<const DeviceRequest>> requests{};
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::DeviceOptions::Adapter> : EnumTable<haylen::gpu::DeviceOptions::Adapter> {
    static constexpr std::array<Entry, 3> kNames{{{"highPerformance", Value::HighPerformance}, {"lowPower", Value::LowPower}, {"software", Value::Software}}};
};

} // namespace haylen::core
