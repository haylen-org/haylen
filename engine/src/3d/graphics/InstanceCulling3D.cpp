#include "3d/graphics/InstanceCulling3D.hpp"

#include <algorithm>

#include "3d/graphics/DepthPyramid3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics3d {

void InstanceCulling3D::clear() noexcept {
    tasks.clear();
    targets.clear();
    reserved = 0;
    dispatched = {};
}

std::uint32_t InstanceCulling3D::add(const Task& task) {
    tasks.push_back(task);
    targets.push_back(reserved);
    reserved += task.count;
    return static_cast<std::uint32_t>(tasks.size() - 1);
}

bool InstanceCulling3D::has(Test test) const noexcept {
    return std::ranges::find(tasks, test, &Task::test) != tasks.end();
}

std::size_t InstanceCulling3D::write(graphics::Device& device, const Sight& sight) {
    if (tasks.empty()) {
        return 0;
    }

    blocks.assign(tasks.size() * gpu::Device::kUniformBufferAlignment, std::byte{0});
    words.assign(tasks.size() * kArgumentWords, 0U);
    for (std::size_t index = 0; index < tasks.size(); ++index) {
        const TaskBlock block = makeBlock(index, sight);
        std::ranges::copy(std::as_bytes(std::span(&block, 1)), blocks.begin() + static_cast<std::ptrdiff_t>(index * gpu::Device::kUniformBufferAlignment));
        words[index * kArgumentWords] = tasks[index].indexCount;
        words[index * kArgumentWords + 2] = tasks[index].firstIndex;
    }

    const std::span<const std::byte> argumentBytes = std::as_bytes(std::span(words));
    grow(device, params, blocks.size(), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-culling3d-params", .announcesLoss = false});
    grow(device, kept, static_cast<std::size_t>(reserved) * sizeof(std::uint32_t), {.usage = {.vertex = true, .storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-culling3d-kept", .announcesLoss = false});
    grow(device, arguments, argumentBytes.size(), {.usage = {.storage = true, .indirect = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-culling3d-arguments", .announcesLoss = false});
    device.writeBuffer(params, 0, blocks);
    device.writeBuffer(arguments, 0, argumentBytes);
    return blocks.size() + argumentBytes.size();
}

InstanceCulling3D::TaskBlock InstanceCulling3D::makeBlock(std::size_t index, const Sight& sight) const noexcept {
    const Task& task = tasks[index];
    TaskBlock block{.viewProjection = sight.viewProjection.values};
    for (std::size_t plane = 0; plane < task.planeCount; ++plane) {
        const math::Vec4 numbers = task.planes[plane].getCoefficients();
        block.planes[plane] = {numbers.x, numbers.y, numbers.z, numbers.w};
    }

    const std::uint32_t word = static_cast<std::uint32_t>(index) * kArgumentWords + kCountWord;
    block.sphere = {task.sphere.center.x, task.sphere.center.y, task.sphere.center.z, task.sphere.radius};
    block.screen = {static_cast<float>(sight.width), static_cast<float>(sight.height), sight.depthScale, sight.depthOffset};
    block.range = {static_cast<std::int32_t>(task.first), static_cast<std::int32_t>(task.count), static_cast<std::int32_t>(targets[index]), static_cast<std::int32_t>(word)};
    block.flags = {static_cast<std::int32_t>(task.planeCount), DepthPyramid3D::countLevels(sight.width, sight.height), sight.reversed ? 1 : 0, 0};
    return block;
}

std::size_t InstanceCulling3D::dispatch(graphics::Device& device, graphics::FrameComposer& composer, const Dispatch& options) {
    bool& done = dispatched[static_cast<std::size_t>(options.test)];
    if (done || !has(options.test)) {
        return 0;
    }

    done = true;
    gpu::Device& gpu = device.getGpu();
    gpu::Device::ComputeBindings bindings;
    bindings.storageBuffers[kKeptStorage] = kept.getGpuBuffer();
    bindings.storageBuffers[kArgumentsStorage] = arguments.getGpuBuffer();
    if (options.test == Test::Occluders) {
        bindings.storageBuffers[kPyramidStorage] = options.pyramid;
    }

    std::size_t tested = 0;
    composer.beginComputePass("haylen-culling3d");
    gpu.applyComputePipeline(options.pipeline);
    for (std::size_t index = 0; index < tasks.size(); ++index) {
        const Task& task = tasks[index];
        if (task.test != options.test || (options.castsOnly && !task.casts)) {
            continue;
        }

        bindings.uniformBuffers[kParamsBlock] = {.buffer = params.getGpuBuffer(), .offset = index * gpu::Device::kUniformBufferAlignment};
        bindings.storageBuffers[kRecordsStorage] = task.records;
        bindings.storageBuffers[kPlacesStorage] = task.places;
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(static_cast<int>((task.count + kWorkgroupSize - 1) / kWorkgroupSize), 1, 1);
        tested += task.count;
    }

    composer.endComputePass();
    return tested;
}

gpu::Device::IndirectDraws InstanceCulling3D::getDraw(std::uint32_t task) const noexcept {
    return {.arguments = arguments.getGpuBuffer(), .offset = static_cast<std::size_t>(task) * gpu::Device::kIndexedDrawArgumentsSize, .count = 1};
}

// A buffer grows to twice its size, so a count of copies that climbs makes few buffers.
void InstanceCulling3D::grow(graphics::Device& device, graphics::Buffer& buffer, std::size_t bytes, const graphics::Buffer::Options& options) {
    if (!buffer.isValid() || buffer.getSize() < bytes) {
        buffer = device.createBuffer(std::max(bytes, buffer.isValid() ? buffer.getSize() * 2 : 0), options);
    }
}

} // namespace haylen::graphics3d
