#pragma once

#include <volk.h>

#include <cstdint>
#include <functional>
#include <vector>

#include "gpu/support/ImageOwner.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::test {

// A `VkImage` with memory of its own on the device of the test, which rests in the layout of color or depth attachments, as the images of the swapchains of OpenXR do, and which the test reads through a buffer on the queue of the device.
class VulkanImageOwner final : public ImageOwner {
  public:
    VulkanImageOwner(const gpu::NativeHandles& handles, const Layout& value);
    ~VulkanImageOwner() override;

    [[nodiscard]] std::vector<std::uint8_t> read(int layer) override;
    [[nodiscard]] ::testing::AssertionResult release() override;

  protected:
    [[nodiscard]] std::uint64_t getHandle() const override;

  private:
    [[nodiscard]] std::uint32_t findMemory(std::uint32_t types, VkMemoryPropertyFlags flags) const;
    void submit(const std::function<void(VkCommandBuffer)>& record);
    void barrier(VkCommandBuffer commands, VkImageLayout from, VkImageLayout to) const;
    void destroy() noexcept;

    static void check(VkResult result, const char* message);

    VolkDeviceTable vk{};
    VkDevice device = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    std::uint32_t queueFamily = 0;
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    VkImageLayout restLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
};

} // namespace haylen::test
