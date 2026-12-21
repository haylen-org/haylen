#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <volk.h>

#include <vk_mem_alloc.h>

#include "gpu/FrameArena.hpp"

namespace haylen::gpu::vulkan {

class Context;

// Makes the chunks of a frame arena as buffers that stay mapped, each with memory of its own, and keeps the handles of the buffers it destroyed, which Vulkan may give to buffers made later, so whatever names a buffer by its handle forgets them.
class UploadMemory final {
  public:
    struct Memory {
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        std::byte* data = nullptr;
    };

    using Arena = FrameArena<UploadMemory>;

    UploadMemory(const Context& owner, VkBufferUsageFlags bufferUsage, std::string_view name) : context(owner), usage(bufferUsage), label(name) {}

    [[nodiscard]] Memory make(std::size_t size);
    void release(Memory& memory) noexcept;

    [[nodiscard]] static std::byte* getData(const Memory& memory) noexcept {
        return memory.data;
    }

    // Makes what the current frame of the arena wrote visible to the GPU, on memory that the CPU does not keep coherent.
    void flush(const Arena& arena) const;

    // The buffers destroyed since the last `clearDestroyed`.
    [[nodiscard]] std::span<const VkBuffer> getDestroyed() const noexcept {
        return destroyed;
    }

    void clearDestroyed() noexcept {
        destroyed.clear();
    }

  private:
    const Context& context;
    VkBufferUsageFlags usage = 0;
    std::string label;
    std::vector<VkBuffer> destroyed;
    std::size_t living = 0;
};

} // namespace haylen::gpu::vulkan
