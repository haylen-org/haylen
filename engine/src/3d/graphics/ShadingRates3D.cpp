#include "3d/graphics/ShadingRates3D.hpp"

#include <span>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics3d {

bool ShadingRates3D::runs(const gpu::Device::Capabilities& capabilities) noexcept {
    return capabilities.shadingRateTile > 0 && capabilities.compute && capabilities.maxComputeStorageBuffers >= 1;
}

void ShadingRates3D::prepare(graphics::Device& device, int viewWidth, int viewHeight) {
    if (image.isValid() && width == viewWidth && height == viewHeight) {
        return;
    }

    const int tile = device.getGpu().getCapabilities().shadingRateTile;
    width = viewWidth;
    height = viewHeight;
    columns = divide(width, tile);
    rows = divide(height, tile);
    image = device.makeImage({.width = columns, .height = rows, .format = gpu::Device::PixelFormat::R8, .kind = gpu::Device::ImageKind::ShadingRate, .label = "haylen-rates3d"});

    constexpr int kAlignment = static_cast<int>(gpu::Device::kBlockRowAlignment);
    const std::size_t bytes = static_cast<std::size_t>(divide(columns, kAlignment)) * gpu::Device::kBlockRowAlignment * static_cast<std::size_t>(rows);
    rates = device.createBuffer(bytes, {.usage = {.storage = true, .copySource = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-rates3d", .announcesLoss = false});
    if (!params.isValid()) {
        params = device.createBuffer(kBlockSize, {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-rates3d-params", .announcesLoss = false});
    }
}

// Once every tile took its turn at the whole rate in a picture that holds still, no turn finds anything new, so the rates hold still with it.
void ShadingRates3D::write(graphics::Device& device, const Frame& frame) const {
    constexpr int kAlignment = static_cast<int>(gpu::Device::kBlockRowAlignment);
    const std::int32_t turn = frame.stillFrames < kTurn ? static_cast<std::int32_t>(frame.number % kTurn) : -1;
    const Block block{
        .view = {frame.width, frame.height, device.getGpu().getCapabilities().shadingRateTile, turn},
        .tiles = {columns, rows, divide(columns, kAlignment) * kAlignment / kWordTiles, 0},
        .settings = {frame.contrast, frame.exposure, 0.0F, 0.0F},
    };
    device.writeBuffer(params, 0, std::as_bytes(std::span(&block, 1)));
}

void ShadingRates3D::measure(graphics::Device& device, graphics::FrameComposer& composer, gpu::Device::Pipeline pipeline, const Images& images) const {
    gpu::Device& gpu = device.getGpu();
    gpu::Device::ComputeBindings bindings;
    bindings.uniformBuffers[kParamsBlock] = {.buffer = params.getGpuBuffer()};
    bindings.storageBuffers[kRatesStorage] = rates.getGpuBuffer();
    bindings.textures[kLightSlot] = images.previousLight;
    bindings.textures[kMotionSlot] = images.motion;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});

    composer.beginComputePass("haylen-rates3d");
    gpu.applyComputePipeline(pipeline);
    gpu.applyComputeBindings(bindings);
    gpu.dispatch(divide(columns, kWordTiles * kWorkgroupSide), divide(rows, kWorkgroupSide), 1);
    composer.endComputePass();
    gpu.copyBlocks(rates.getGpuBuffer(), 0, image.get(), 0, 0);
}

int ShadingRates3D::divide(int value, int size) noexcept {
    return (value + size - 1) / size;
}

} // namespace haylen::graphics3d
