#include "gpu/vulkan/UploadMemory.hpp"

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

// Each chunk owns its memory, so a chunk that a burst of uploads made never shares a memory block with the images and buffers of the app, where a chunk that stays would keep the block of released images from going back, as on a GPU whose memory the CPU shares, which keeps both in one kind of memory.
UploadMemory::Memory UploadMemory::make(std::size_t size) {
    destroyed.reserve(destroyed.size() + living + 1);
    const VkBufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = nullptr, .flags = 0, .size = size, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr};
    const VmaAllocationCreateInfo memory{.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO, .requiredFlags = 0, .preferredFlags = 0, .memoryTypeBits = 0, .pool = VK_NULL_HANDLE, .pUserData = nullptr, .priority = 0.0F, .minAlignment = 0};
    Memory made;
    VmaAllocationInfo allocated{};
    Context::check(vmaCreateBuffer(context.getAllocator(), &info, &memory, &made.buffer, &made.allocation, &allocated), "make an upload buffer");
    made.data = static_cast<std::byte*>(allocated.pMappedData);
    context.setName(VK_OBJECT_TYPE_BUFFER, made.buffer, label);
    ++living;
    return made;
}

// Every buffer holds its place in the list of the destroyed ones from the moment it is made, so a release never allocates.
void UploadMemory::release(Memory& memory) noexcept {
    --living;
    destroyed.push_back(memory.buffer);
    vmaDestroyBuffer(context.getAllocator(), memory.buffer, memory.allocation);
}

void UploadMemory::flush(const Arena& arena) const {
    // clang-format off
    arena.forWritten([this](const Memory& memory, std::size_t written) {
        vmaFlushAllocation(context.getAllocator(), memory.allocation, 0, written);
    });
    // clang-format on
}

} // namespace haylen::gpu::vulkan
