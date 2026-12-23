#include "gpu/support/vulkan/VulkanImageOwner.hpp"

#include <bit>
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace haylen::test {

VulkanImageOwner::VulkanImageOwner(const gpu::NativeHandles& handles, const Layout& value) : ImageOwner(value), device(reinterpret_cast<VkDevice>(static_cast<std::uintptr_t>(handles.device))), physicalDevice(reinterpret_cast<VkPhysicalDevice>(static_cast<std::uintptr_t>(handles.physicalDevice))), queue(reinterpret_cast<VkQueue>(static_cast<std::uintptr_t>(handles.queue))), queueFamily(handles.queueFamily) {
    volkLoadDeviceTable(&vk, device);
    if (layout.depth) {
        aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
        restLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    }

    const VkFormat format = layout.depth ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM;
    const VkImageUsageFlags attachment = layout.depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    const VkImageCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = nullptr, .flags = 0, .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = {static_cast<std::uint32_t>(layout.width), static_cast<std::uint32_t>(layout.height), 1}, .mipLevels = 1, .arrayLayers = static_cast<std::uint32_t>(layout.layers), .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = attachment | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    check(vk.vkCreateImage(device, &info, nullptr, &image), "Vulkan made no image for the test.");

    VkMemoryRequirements requirements{};
    vk.vkGetImageMemoryRequirements(device, image, &requirements);
    const VkMemoryAllocateInfo allocation{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = nullptr, .allocationSize = requirements.size, .memoryTypeIndex = findMemory(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)};
    try {
        check(vk.vkAllocateMemory(device, &allocation, nullptr, &memory), "Vulkan gave no memory to the image of the test.");
        check(vk.vkBindImageMemory(device, image, memory, 0), "Vulkan bound no memory to the image of the test.");
        // clang-format off
        submit([this](VkCommandBuffer commands) {
            barrier(commands, VK_IMAGE_LAYOUT_UNDEFINED, restLayout);
        });
        // clang-format on
    } catch (...) {
        destroy();
        throw;
    }
}

VulkanImageOwner::~VulkanImageOwner() {
    destroy();
}

std::uint64_t VulkanImageOwner::getHandle() const {
    return std::bit_cast<std::uint64_t>(image);
}

// The copy waits for every write before it on the queue, so it reads what the frames of the device drew, and leaves the image in the layout of its attachments again.
std::vector<std::uint8_t> VulkanImageOwner::read(int layer) {
    const VkDeviceSize size = static_cast<VkDeviceSize>(layout.width) * static_cast<VkDeviceSize>(layout.height) * 4U;
    const VkBufferCreateInfo bufferInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = nullptr, .flags = 0, .size = size, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr};
    VkBuffer buffer = VK_NULL_HANDLE;
    check(vk.vkCreateBuffer(device, &bufferInfo, nullptr, &buffer), "Vulkan made no buffer that the test reads.");

    VkMemoryRequirements requirements{};
    vk.vkGetBufferMemoryRequirements(device, buffer, &requirements);
    const VkMemoryAllocateInfo allocation{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = nullptr, .allocationSize = requirements.size, .memoryTypeIndex = findMemory(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)};
    VkDeviceMemory readable = VK_NULL_HANDLE;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size));
    try {
        check(vk.vkAllocateMemory(device, &allocation, nullptr, &readable), "Vulkan gave no memory to the buffer that the test reads.");
        check(vk.vkBindBufferMemory(device, buffer, readable, 0), "Vulkan bound no memory to the buffer that the test reads.");

        const VkBufferImageCopy region{.bufferOffset = 0, .bufferRowLength = 0, .bufferImageHeight = 0, .imageSubresource = {.aspectMask = aspect, .mipLevel = 0, .baseArrayLayer = static_cast<std::uint32_t>(layer), .layerCount = 1}, .imageOffset = {}, .imageExtent = {static_cast<std::uint32_t>(layout.width), static_cast<std::uint32_t>(layout.height), 1}};
        // clang-format off
        submit([this, buffer, &region](VkCommandBuffer commands) {
            barrier(commands, restLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            vk.vkCmdCopyImageToBuffer(commands, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
            barrier(commands, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, restLayout);
        });
        // clang-format on

        void* mapped = nullptr;
        check(vk.vkMapMemory(device, readable, 0, size, 0, &mapped), "Vulkan mapped no buffer that the test reads.");
        std::memcpy(pixels.data(), mapped, pixels.size());
        vk.vkUnmapMemory(device, readable);
    } catch (...) {
        vk.vkDestroyBuffer(device, buffer, nullptr);
        vk.vkFreeMemory(device, readable, nullptr);
        throw;
    }

    vk.vkDestroyBuffer(device, buffer, nullptr);
    vk.vkFreeMemory(device, readable, nullptr);
    return pixels;
}

// Vulkan counts no references, so the validation of the API reports a view or a framebuffer of the device that still names the image once it is gone.
::testing::AssertionResult VulkanImageOwner::release() {
    destroy();
    return ::testing::AssertionSuccess();
}

std::uint32_t VulkanImageOwner::findMemory(std::uint32_t types, VkMemoryPropertyFlags flags) const {
    VkPhysicalDeviceMemoryProperties properties{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &properties);
    for (std::uint32_t index = 0; index < properties.memoryTypeCount; ++index) {
        const bool allowed = (types & (1U << index)) != 0;
        if (allowed && (properties.memoryTypes[index].propertyFlags & flags) == flags) {
            return index;
        }
    }

    throw std::runtime_error("The GPU of the test has no memory of the kind that the test needs.");
}

// Records commands into a command buffer of the test, which the queue of the device runs after what the device submitted before the call returns.
void VulkanImageOwner::submit(const std::function<void(VkCommandBuffer)>& record) {
    const VkCommandPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .pNext = nullptr, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = queueFamily};
    VkCommandPool pool = VK_NULL_HANDLE;
    check(vk.vkCreateCommandPool(device, &poolInfo, nullptr, &pool), "Vulkan made no command pool for the test.");

    const VkCommandBufferAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .pNext = nullptr, .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VkCommandBuffer commands = VK_NULL_HANDLE;
    const VkResult allocated = vk.vkAllocateCommandBuffers(device, &allocateInfo, &commands);
    if (allocated != VK_SUCCESS) {
        vk.vkDestroyCommandPool(device, pool, nullptr);
        check(allocated, "Vulkan made no command buffer for the test.");
    }

    const VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .pNext = nullptr, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, .pInheritanceInfo = nullptr};
    vk.vkBeginCommandBuffer(commands, &beginInfo);
    record(commands);
    vk.vkEndCommandBuffer(commands);

    const VkSubmitInfo submitInfo{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .pNext = nullptr, .waitSemaphoreCount = 0, .pWaitSemaphores = nullptr, .pWaitDstStageMask = nullptr, .commandBufferCount = 1, .pCommandBuffers = &commands, .signalSemaphoreCount = 0, .pSignalSemaphores = nullptr};
    const VkResult submitted = vk.vkQueueSubmit(queue, 1, &submitInfo, VK_NULL_HANDLE);
    const VkResult finished = submitted == VK_SUCCESS ? vk.vkQueueWaitIdle(queue) : submitted;
    vk.vkDestroyCommandPool(device, pool, nullptr);
    check(finished, "The queue of the device ran no commands of the test.");
}

void VulkanImageOwner::barrier(VkCommandBuffer commands, VkImageLayout from, VkImageLayout to) const {
    const VkImageMemoryBarrier moved{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, .oldLayout = from, .newLayout = to, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image, .subresourceRange = {.aspectMask = aspect, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = VK_REMAINING_ARRAY_LAYERS}};
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &moved);
}

void VulkanImageOwner::destroy() noexcept {
    vk.vkDestroyImage(device, image, nullptr);
    vk.vkFreeMemory(device, memory, nullptr);
    image = VK_NULL_HANDLE;
    memory = VK_NULL_HANDLE;
}

void VulkanImageOwner::check(VkResult result, const char* message) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(message);
    }
}

} // namespace haylen::test
