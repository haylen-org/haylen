#include "3d/graphics/DepthPyramid3D.hpp"

#include <algorithm>
#include <span>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics3d {

int DepthPyramid3D::countLevels(int width, int height) noexcept {
    int side = divide(std::max(width, height), kStep);
    int count = 1;
    while (side > kLastSide) {
        side = divide(side, kStep);
        ++count;
    }

    return count;
}

void DepthPyramid3D::prepare(graphics::Device& device, int viewWidth, int viewHeight, gpu::Device::PixelFormat format, bool reversed) {
    if (image.isValid() && width == viewWidth && height == viewHeight) {
        return;
    }

    width = viewWidth;
    height = viewHeight;
    image = device.makeImage({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-occluders3d"});

    std::vector<std::byte> bytes(static_cast<std::size_t>(countLevels(width, height)) * gpu::Device::kUniformBufferAlignment);
    std::array<std::int32_t, 4> source{width, height, 0, 0};
    std::int32_t numbers = 0;
    for (std::size_t offset = 0; offset < bytes.size(); offset += gpu::Device::kUniformBufferAlignment) {
        const LevelBlock block{.source = source, .target = {divide(source[0], kStep), divide(source[1], kStep), numbers, reversed ? 1 : 0}};
        std::ranges::copy(std::as_bytes(std::span(&block, 1)), bytes.begin() + static_cast<std::ptrdiff_t>(offset));
        source = block.target;
        numbers += source[0] * source[1];
    }

    params = device.createBuffer(bytes, {.usage = {.uniform = true}, .label = "haylen-pyramid3d-params"});
    levels = device.createBuffer(static_cast<std::size_t>(numbers) * sizeof(float), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-pyramid3d", .announcesLoss = false});
}

void DepthPyramid3D::build(graphics::Device& device, graphics::FrameComposer& composer, const Pipelines& pipelines) const {
    gpu::Device& gpu = device.getGpu();
    composer.beginComputePass("haylen-pyramid3d");
    int columns = width;
    int rows = height;
    const int count = countLevels(width, height);
    for (int level = 0; level < count; ++level) {
        columns = divide(columns, kStep);
        rows = divide(rows, kStep);
        gpu::Device::ComputeBindings bindings;
        bindings.uniformBuffers[kParamsBlock] = {.buffer = params.getGpuBuffer(), .offset = static_cast<std::size_t>(level) * gpu::Device::kUniformBufferAlignment};
        bindings.storageBuffers[kLevelsStorage] = levels.getGpuBuffer();
        if (level == 0) {
            bindings.textures[kDepthSlot] = image.get();
            bindings.samplers[kDepthSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
        }

        gpu.applyComputePipeline(level == 0 ? pipelines.first : pipelines.later);
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(divide(columns, kWorkgroupSide), divide(rows, kWorkgroupSide), 1);
    }

    composer.endComputePass();
}

int DepthPyramid3D::divide(int value, int size) noexcept {
    return (value + size - 1) / size;
}

} // namespace haylen::graphics3d
