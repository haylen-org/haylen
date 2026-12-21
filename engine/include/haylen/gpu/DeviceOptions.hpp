#pragma once

namespace haylen::gpu {

// How a GPU device starts, which every device reads when it is created.
struct DeviceOptions {
    // Whether the device turns on the validation of its graphics API and the labels of its objects, which Debug builds and tests do.
    bool validation = false;

    // Whether the device prefers the software rasterizer of its graphics API, such as WARP on Direct3D, which draws where no GPU does and the same pixels on every machine. A device whose API has no software rasterizer ignores it.
    bool software = false;

    // Whether the device prefers the GPU that uses the least power, such as the integrated GPU of a laptop that has two, to the most powerful one. A device whose API does not tell its GPUs apart ignores it.
    bool lowPower = false;

    // Whether the swapchains of the device hold extended range, whose pixels are half floats of `Rgba16Float` that hold the colors of sRGB with its curve continued past 1, where 1 is the white of standard content, so everything drawn in standard range looks the same and a display of high dynamic range shows the light above that white. A device that makes no swapchain of extended range on its system makes standard ones, as `Device::getDynamicRange` tells.
    bool extendedRange = false;

    // Whether the swapchains of the device show the colors of Display P3, whose red and green reach further than those of sRGB, with the curve of sRGB. A swapchain of standard range then takes encoded colors of Display P3, and one of extended range already holds them as colors of sRGB below 0 and above 1. A device whose system shows no Display P3 makes swapchains of sRGB, as `Device::getGamut` tells.
    bool displayP3 = false;
};

} // namespace haylen::gpu
