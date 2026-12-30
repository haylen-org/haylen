#pragma once

#include <webgpu/webgpu.h>

#include <cstddef>
#include <cstdint>

#include "gpu/ResourceSets.hpp"

namespace haylen::gpu::webgpu {

// The bind groups of the storage buffers, storage images, textures and samplers of draws and dispatches, kept by the layout they follow and the buffers, images and samplers they hold, so a frame that binds what an earlier frame bound creates nothing. Groups that no frame used for a while go away, and so do the groups of the buffers, images and samplers that a frame destroys, in one pass over the groups at its end.
class BindGroupCache final {
  public:
    // The frames a group stays unused before it goes away.
    static constexpr std::uint64_t kIdleFrames = 240;

    // The handle of a layout with the ids of what the program binds in each slot.
    using Key = ResourceSets<WGPUBindGroup>::Key;

    BindGroupCache() = default;
    BindGroupCache(const BindGroupCache&) = delete;
    BindGroupCache& operator=(const BindGroupCache&) = delete;
    ~BindGroupCache();

    // A key of the layout with empty slots.
    [[nodiscard]] static Key makeKey(WGPUBindGroupLayout layout) noexcept;

    // The group of the key, marked used in the frame, or none.
    [[nodiscard]] WGPUBindGroup find(const Key& key, std::uint64_t frame) noexcept;
    void add(const Key& key, WGPUBindGroup group, std::uint64_t frame);

    void forgetBuffer(std::uint64_t id) noexcept;
    void forgetImage(std::uint64_t id) noexcept;
    void forgetSampler(std::uint64_t id) noexcept;

    // Ends a frame: releases the groups of what it destroyed and, once in `kIdleFrames`, those that no frame used for that long.
    void endFrame(std::uint64_t frame);

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t capacity() const noexcept;

  private:
    ResourceSets<WGPUBindGroup> groups;
    std::uint64_t lastTrim = 0;
};

} // namespace haylen::gpu::webgpu
