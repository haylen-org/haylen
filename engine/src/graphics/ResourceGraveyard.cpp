#include "graphics/ResourceGraveyard.hpp"

#include <utility>

namespace haylen::graphics {

void ResourceGraveyard::Dead::clear() noexcept {
    images.clear();
    buffers.clear();
    programs.clear();
    pipelines.clear();
    samplers.clear();
    querySets.clear();
}

void ResourceGraveyard::bury(gpu::Device::Image image) {
    std::scoped_lock lock(mutex);
    buried.images.push_back(image);
}

void ResourceGraveyard::bury(gpu::Device::Buffer buffer) {
    std::scoped_lock lock(mutex);
    buried.buffers.push_back(buffer);
}

void ResourceGraveyard::bury(gpu::Device::Program program) {
    std::scoped_lock lock(mutex);
    buried.programs.push_back(program);
}

void ResourceGraveyard::bury(gpu::Device::Pipeline pipeline) {
    std::scoped_lock lock(mutex);
    buried.pipelines.push_back(pipeline);
}

void ResourceGraveyard::bury(gpu::Device::Sampler sampler) {
    std::scoped_lock lock(mutex);
    buried.samplers.push_back(sampler);
}

void ResourceGraveyard::bury(gpu::Device::QuerySet queries) {
    std::scoped_lock lock(mutex);
    buried.querySets.push_back(queries);
}

void ResourceGraveyard::collect(gpu::Device& device) {
    {
        std::scoped_lock lock(mutex);
        std::swap(buried, collected);
    }

    // Pipelines go before the programs they were made from.
    for (const gpu::Device::Pipeline pipeline : collected.pipelines) {
        device.destroy(pipeline);
    }

    for (const gpu::Device::Program program : collected.programs) {
        device.destroy(program);
    }

    for (const gpu::Device::Image image : collected.images) {
        device.destroy(image);
    }

    for (const gpu::Device::Buffer buffer : collected.buffers) {
        device.destroy(buffer);
    }

    for (const gpu::Device::Sampler sampler : collected.samplers) {
        device.destroy(sampler);
    }

    for (const gpu::Device::QuerySet queries : collected.querySets) {
        device.destroy(queries);
    }

    collected.clear();
}

} // namespace haylen::graphics
