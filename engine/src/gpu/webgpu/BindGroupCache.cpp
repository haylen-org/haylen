#include "gpu/webgpu/BindGroupCache.hpp"

#include <bit>

namespace haylen::gpu::webgpu {

BindGroupCache::~BindGroupCache() {
    groups.releaseUnused([](std::uint64_t) { return true; }, wgpuBindGroupRelease);
}

BindGroupCache::Key BindGroupCache::makeKey(WGPUBindGroupLayout layout) noexcept {
    return {.layout = std::bit_cast<std::uintptr_t>(layout)};
}

WGPUBindGroup BindGroupCache::find(const Key& key, std::uint64_t frame) noexcept {
    const WGPUBindGroup* found = groups.find(key, frame);
    return found != nullptr ? *found : nullptr;
}

void BindGroupCache::add(const Key& key, WGPUBindGroup group, std::uint64_t frame) {
    groups.add(key, group, frame);
}

void BindGroupCache::forgetBuffer(std::uint64_t id) noexcept {
    groups.forget(ResourceSets<WGPUBindGroup>::Kind::Buffer, id);
}

void BindGroupCache::forgetImage(std::uint64_t id) noexcept {
    groups.forget(ResourceSets<WGPUBindGroup>::Kind::Image, id);
}

void BindGroupCache::forgetSampler(std::uint64_t id) noexcept {
    groups.forget(ResourceSets<WGPUBindGroup>::Kind::Sampler, id);
}

void BindGroupCache::endFrame(std::uint64_t frame) {
    groups.collect(wgpuBindGroupRelease);
    if (frame - lastTrim < kIdleFrames) {
        return;
    }

    lastTrim = frame;
    groups.releaseUnused([frame](std::uint64_t used) { return frame - used > kIdleFrames; }, wgpuBindGroupRelease);
}

std::size_t BindGroupCache::size() const noexcept {
    return groups.size();
}

std::size_t BindGroupCache::capacity() const noexcept {
    return groups.capacity();
}

} // namespace haylen::gpu::webgpu
