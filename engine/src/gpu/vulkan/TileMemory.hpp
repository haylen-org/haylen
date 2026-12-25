#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include <volk.h>

#include <vk_mem_alloc.h>

#include "gpu/TileSlots.hpp"

namespace haylen::gpu::vulkan {

class Context;

// The memory of a tile pool, one piece that the binds of sparse images name by its tiles. Its images hold on to it until the GPU finished with them.
class TileMemory final {
  public:
    // Throws `std::runtime_error` when the GPU has no memory for the tiles.
    TileMemory(const Context& context, int tiles, std::uint32_t memoryTypes, std::string_view label);
    TileMemory(const TileMemory&) = delete;
    TileMemory& operator=(const TileMemory&) = delete;
    ~TileMemory();

    [[nodiscard]] TileSlots& getSlots() noexcept {
        return slots;
    }
    [[nodiscard]] VkDeviceMemory getMemory() const noexcept {
        return memory;
    }

    // The place of a tile in the memory.
    [[nodiscard]] VkDeviceSize getOffset(std::uint32_t slot) const noexcept;

  private:
    VmaAllocator allocator = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize start = 0;
    TileSlots slots;
};

} // namespace haylen::gpu::vulkan
