#pragma once

#include <cstddef>
#include <vector>

#include <volk.h>

namespace haylen::gpu::vulkan {

class Context;

// The tiles of sparse images that a frame gives memory or takes it from, which run on the queue between the frames before it and the frame itself.
class SparseBinds final {
  public:
    // A tile of an image before its tail, by its number among the tiles of the image, and a tile of the tail, by its place in the memory of the image. Memory without a handle takes the memory back.
    void add(VkImage image, std::size_t tile, const VkSparseImageMemoryBind& bind);
    void add(VkImage image, std::size_t tile, const VkSparseMemoryBind& bind);

    [[nodiscard]] bool isEmpty() const noexcept {
        return binds.empty();
    }

    // Runs the binds once the GPU finished every command before them, which signals `idle` for it, and signals `bound` for the frame. Returns what the queue answers, and forgets the binds.
    [[nodiscard]] VkResult submit(const Context& context, VkSemaphore idle, VkSemaphore bound);

    void clear() noexcept {
        binds.clear();
    }

  private:
    struct Bind {
        VkImage image = VK_NULL_HANDLE;
        std::size_t tile = 0;
        bool tail = false;
        VkSparseImageMemoryBind place{};
        VkSparseMemoryBind range{};
    };

    void keepLast();

    std::vector<Bind> binds;
    std::vector<VkSparseImageMemoryBind> places;
    std::vector<VkSparseMemoryBind> ranges;
    std::vector<VkSparseImageMemoryBindInfo> images;
    std::vector<VkSparseImageOpaqueMemoryBindInfo> tails;
};

} // namespace haylen::gpu::vulkan
