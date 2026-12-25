#include "gpu/vulkan/TileMemory.hpp"

#include <format>

#include "gpu/vulkan/Context.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::vulkan {

TileMemory::TileMemory(const Context& context, int tiles, std::uint32_t memoryTypes, std::string_view label) : allocator(context.getAllocator()), slots(tiles) {
    const VkMemoryRequirements requirements{.size = static_cast<VkDeviceSize>(tiles) * gpu::Device::kTileBytes, .alignment = gpu::Device::kTileBytes, .memoryTypeBits = memoryTypes};
    const VmaAllocationCreateInfo info{.flags = 0, .usage = VMA_MEMORY_USAGE_UNKNOWN, .requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, .preferredFlags = 0, .memoryTypeBits = 0, .pool = VK_NULL_HANDLE, .pUserData = nullptr, .priority = 0.0F, .minAlignment = 0};
    VmaAllocationInfo allocated{};
    Context::check(vmaAllocateMemory(allocator, &requirements, &info, &allocation, &allocated), std::format("make the {} tiles of \"{}\"", tiles, label));
    memory = allocated.deviceMemory;
    start = allocated.offset;
}

TileMemory::~TileMemory() {
    vmaFreeMemory(allocator, allocation);
}

VkDeviceSize TileMemory::getOffset(std::uint32_t slot) const noexcept {
    return start + static_cast<VkDeviceSize>(slot) * gpu::Device::kTileBytes;
}

} // namespace haylen::gpu::vulkan
