#include "gpu/vulkan/SparseBinds.hpp"

#include <algorithm>
#include <cstdint>
#include <tuple>

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

void SparseBinds::add(VkImage image, std::size_t tile, const VkSparseImageMemoryBind& bind) {
    binds.push_back({.image = image, .tile = tile, .tail = false, .place = bind, .range = {}});
}

void SparseBinds::add(VkImage image, std::size_t tile, const VkSparseMemoryBind& bind) {
    binds.push_back({.image = image, .tile = tile, .tail = true, .place = {}, .range = bind});
}

// A batch of Vulkan binds each tile once, so the last bind of a tile that changed several times in the frame stays, next to the others of its image.
void SparseBinds::keepLast() {
    const auto order = [](const Bind& bind) { return std::tuple(bind.image, bind.tail, bind.tile); };
    std::ranges::stable_sort(binds, {}, order);
    std::size_t kept = 0;
    for (std::size_t index = 0; index < binds.size(); ++index) {
        if (index + 1 == binds.size() || order(binds[index]) != order(binds[index + 1])) {
            binds[kept++] = binds[index];
        }
    }

    binds.resize(kept);
}

// The signal of a submission without commands waits for every command before it, since a semaphore that a submission signals comes after all that the queue took earlier.
VkResult SparseBinds::submit(const Context& context, VkSemaphore idle, VkSemaphore bound) {
    keepLast();

    // The infos point into the lists, which hold their room before the first pointer is taken.
    places.clear();
    ranges.clear();
    images.clear();
    tails.clear();
    places.reserve(binds.size());
    ranges.reserve(binds.size());
    for (std::size_t first = 0; first < binds.size();) {
        std::size_t end = first;
        while (end < binds.size() && binds[end].image == binds[first].image && binds[end].tail == binds[first].tail) {
            ++end;
        }

        const auto count = static_cast<std::uint32_t>(end - first);
        if (binds[first].tail) {
            tails.push_back({.image = binds[first].image, .bindCount = count, .pBinds = ranges.data() + ranges.size()});
            std::ranges::transform(binds.begin() + static_cast<std::ptrdiff_t>(first), binds.begin() + static_cast<std::ptrdiff_t>(end), std::back_inserter(ranges), &Bind::range);
        } else {
            images.push_back({.image = binds[first].image, .bindCount = count, .pBinds = places.data() + places.size()});
            std::ranges::transform(binds.begin() + static_cast<std::ptrdiff_t>(first), binds.begin() + static_cast<std::ptrdiff_t>(end), std::back_inserter(places), &Bind::place);
        }

        first = end;
    }

    const VolkDeviceTable& vk = context.getFunctions();
    const VkSubmitInfo before{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .pNext = nullptr, .waitSemaphoreCount = 0, .pWaitSemaphores = nullptr, .pWaitDstStageMask = nullptr, .commandBufferCount = 0, .pCommandBuffers = nullptr, .signalSemaphoreCount = 1, .pSignalSemaphores = &idle};
    const VkBindSparseInfo info{
        .sType = VK_STRUCTURE_TYPE_BIND_SPARSE_INFO,
        .pNext = nullptr,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &idle,
        .bufferBindCount = 0,
        .pBufferBinds = nullptr,
        .imageOpaqueBindCount = static_cast<std::uint32_t>(tails.size()),
        .pImageOpaqueBinds = tails.data(),
        .imageBindCount = static_cast<std::uint32_t>(images.size()),
        .pImageBinds = images.data(),
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &bound,
    };
    binds.clear();
    const VkResult submitted = vk.vkQueueSubmit(context.getQueue(), 1, &before, VK_NULL_HANDLE);
    return submitted == VK_SUCCESS ? vk.vkQueueBindSparse(context.getQueue(), 1, &info, VK_NULL_HANDLE) : submitted;
}

} // namespace haylen::gpu::vulkan
