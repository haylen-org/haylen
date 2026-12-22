#include "gpu/support/vulkan/VulkanNativeCommands.hpp"

#include <cstdint>

namespace haylen::test {

VulkanNativeCommands::VulkanNativeCommands(const gpu::NativeHandles& handles) {
    volkLoadDeviceTable(&vk, reinterpret_cast<VkDevice>(static_cast<std::uintptr_t>(handles.device)));
}

std::uint32_t VulkanNativeCommands::getClearState() const {
    return static_cast<std::uint32_t>(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
}

void VulkanNativeCommands::clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) {
    const auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<std::uintptr_t>(scope.commands));
    const auto target = reinterpret_cast<VkImage>(static_cast<std::uintptr_t>(image.handle));
    const VkClearColorValue value{.float32 = {color.r, color.g, color.b, color.a}};
    const VkImageSubresourceRange range{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = VK_REMAINING_MIP_LEVELS, .baseArrayLayer = 0, .layerCount = VK_REMAINING_ARRAY_LAYERS};
    vk.vkCmdClearColorImage(commands, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &value, 1, &range);
}

} // namespace haylen::test
