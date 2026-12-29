#include "gpu/vulkan/HardwareBuffers.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

// Windows hands video frames over as the shared textures of Direct3D 11 with the shared fences of Direct3D, which Vulkan imports by their NT handles.
std::span<const char* const> HardwareBuffers::getExtensions() noexcept {
    static constexpr std::array<const char*, 2> kExtensions{VK_KHR_EXTERNAL_MEMORY_WIN32_EXTENSION_NAME, VK_KHR_EXTERNAL_SEMAPHORE_WIN32_EXTENSION_NAME};
    return kExtensions;
}

// A driver may offer the extension of the handles of Windows and import only its own semaphores. A fence of Direct3D that such a driver takes anyway never lets the GPU go on, so the driver says first whether it imports one.
bool HardwareBuffers::importsFences(VkPhysicalDevice gpu, bool timelines) noexcept {
    if (!timelines) {
        return false;
    }

    const VkSemaphoreTypeCreateInfo type{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, .pNext = nullptr, .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE, .initialValue = 0};
    const VkPhysicalDeviceExternalSemaphoreInfo info{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_SEMAPHORE_INFO, .pNext = &type, .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_D3D12_FENCE_BIT};
    VkExternalSemaphoreProperties properties{.sType = VK_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_PROPERTIES, .pNext = nullptr, .exportFromImportedHandleTypes = 0, .compatibleHandleTypes = 0, .externalSemaphoreFeatures = 0};
    vkGetPhysicalDeviceExternalSemaphoreProperties(gpu, &info, &properties);
    return (properties.externalSemaphoreFeatures & VK_EXTERNAL_SEMAPHORE_FEATURE_IMPORTABLE_BIT) != 0;
}

std::uint8_t HardwareBuffers::getFrameImports() noexcept {
    return static_cast<std::uint8_t>(1U << static_cast<unsigned>(gpu::FrameKind::SharedHandle));
}

std::uint8_t HardwareBuffers::getFrameFormats(bool) noexcept {
    const unsigned rgba = 1U << static_cast<unsigned>(gpu::FrameFormat::Rgba8);
    const unsigned bgra = 1U << static_cast<unsigned>(gpu::FrameFormat::Bgra8);
    return static_cast<std::uint8_t>(rgba | bgra);
}

// Direct3D hands its textures from outside Vulkan in a layout that keeps their contents, which Vulkan names the general layout.
HardwareBuffers::Acquire HardwareBuffers::getAcquire() noexcept {
    return {.queueFamily = VK_QUEUE_FAMILY_EXTERNAL, .layout = VK_IMAGE_LAYOUT_GENERAL};
}

// Vulkan names the adapter of Windows of a GPU by its LUID.
std::uint64_t HardwareBuffers::getAdapter(const Context& context) {
    VkPhysicalDeviceIDProperties identity{};
    identity.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES;
    VkPhysicalDeviceProperties2 properties{};
    properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties.pNext = &identity;
    vkGetPhysicalDeviceProperties2(context.getPhysicalDevice(), &properties);
    if (identity.deviceLUIDValid != VK_TRUE) {
        return 0;
    }

    // The bytes of the LUID are the `LowPart` and then the `HighPart` of the `LUID` of Windows.
    std::uint32_t low = 0;
    std::uint32_t high = 0;
    std::memcpy(&low, identity.deviceLUID, sizeof(low));
    std::memcpy(&high, identity.deviceLUID + sizeof(low), sizeof(high));
    return (static_cast<std::uint64_t>(high) << 32U) | low;
}

// The frames of Windows present through the swapchain, so the device draws into no buffer of the platform.
std::optional<HardwareBuffers::Image> HardwareBuffers::make(const Context&, VkExtent2D, VkFormat) {
    return std::nullopt;
}

// The texture of a producer is read as it is, so the size and the format of colors of the frame are those of the texture, as Vulkan requires of every imported texture of Direct3D 11.
std::optional<HardwareBuffers::Image> HardwareBuffers::importFrame(const Context& context, const gpu::Device::ExternalFrame& frame, YcbcrConversions&) {
    const VkFormat format = frame.format == gpu::FrameFormat::Bgra8 ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
    const VkExtent2D extent{static_cast<std::uint32_t>(frame.width), static_cast<std::uint32_t>(frame.height)};
    constexpr VkExternalMemoryHandleTypeFlagBits kHandleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_D3D11_TEXTURE_BIT;

    // The GPU names whether it samples the textures of Direct3D 11 of the format and the size of the frame.
    const VkPhysicalDeviceExternalImageFormatInfo externalInfo{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO, .pNext = nullptr, .handleType = kHandleType};
    const VkPhysicalDeviceImageFormatInfo2 formatInfo{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2, .pNext = &externalInfo, .format = format, .type = VK_IMAGE_TYPE_2D, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = VK_IMAGE_USAGE_SAMPLED_BIT, .flags = 0};
    VkExternalImageFormatProperties externalProperties{.sType = VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES, .pNext = nullptr, .externalMemoryProperties = {}};
    VkImageFormatProperties2 formatProperties{.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2, .pNext = &externalProperties, .imageFormatProperties = {}};
    if (vkGetPhysicalDeviceImageFormatProperties2(context.getPhysicalDevice(), &formatInfo, &formatProperties) != VK_SUCCESS) {
        return std::nullopt;
    }

    const VkExternalMemoryFeatureFlags importable = externalProperties.externalMemoryProperties.externalMemoryFeatures & VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT;
    const VkExtent3D largest = formatProperties.imageFormatProperties.maxExtent;
    if (importable == 0 || extent.width > largest.width || extent.height > largest.height) {
        return std::nullopt;
    }

    const VolkDeviceTable& vk = context.getFunctions();
    const VkDevice device = context.getDevice();
    auto* handle = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(frame.handle));
    VkMemoryWin32HandlePropertiesKHR handleProperties{.sType = VK_STRUCTURE_TYPE_MEMORY_WIN32_HANDLE_PROPERTIES_KHR, .pNext = nullptr, .memoryTypeBits = 0};
    Context::check(vk.vkGetMemoryWin32HandlePropertiesKHR(device, kHandleType, handle, &handleProperties), "read the texture of a video frame");

    Image made{.buffer = handle, .format = format};
    try {
        const VkExternalMemoryImageCreateInfo external{.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, .pNext = nullptr, .handleTypes = kHandleType};
        const VkImageCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = &external, .flags = 0, .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = {extent.width, extent.height, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = VK_IMAGE_USAGE_SAMPLED_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        Context::check(vk.vkCreateImage(device, &info, nullptr, &made.image), "make an image of the texture of a video frame");

        VkMemoryRequirements requirements{};
        vk.vkGetImageMemoryRequirements(device, made.image, &requirements);
        const std::uint32_t memoryTypes = requirements.memoryTypeBits & handleProperties.memoryTypeBits;
        if (memoryTypes == 0) {
            vk.vkDestroyImage(device, made.image, nullptr);
            return std::nullopt;
        }

        // The memory of the texture belongs to the image alone, as Vulkan asks of every imported texture of Direct3D 11, and the import leaves the handle to the producer.
        const VkImportMemoryWin32HandleInfoKHR imported{.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_WIN32_HANDLE_INFO_KHR, .pNext = nullptr, .handleType = kHandleType, .handle = handle, .name = nullptr};
        const VkMemoryDedicatedAllocateInfo dedicated{.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = &imported, .image = made.image, .buffer = VK_NULL_HANDLE};
        const VkMemoryAllocateInfo allocation{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &dedicated, .allocationSize = requirements.size, .memoryTypeIndex = static_cast<std::uint32_t>(std::countr_zero(memoryTypes))};
        Context::check(vk.vkAllocateMemory(device, &allocation, nullptr, &made.memory), "take the memory of the texture of a video frame");
        Context::check(vk.vkBindImageMemory(device, made.image, made.memory, 0), "bind the memory of the texture of a video frame");
    } catch (...) {
        vk.vkDestroyImage(device, made.image, nullptr);
        vk.vkFreeMemory(device, made.memory, nullptr);
        throw;
    }

    return made;
}

// The shared fence of Direct3D becomes a timeline semaphore that waits for the value of the frame, and the import leaves the handle to the producer.
HardwareBuffers::Fence HardwareBuffers::importFence(const Context& context, const gpu::Device::ExternalFrame& frame) {
    const VolkDeviceTable& vk = context.getFunctions();
    const VkDevice device = context.getDevice();
    const VkSemaphoreTypeCreateInfo type{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, .pNext = nullptr, .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE, .initialValue = 0};
    const VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = &type, .flags = 0};
    VkSemaphore semaphore = VK_NULL_HANDLE;
    Context::check(vk.vkCreateSemaphore(device, &info, nullptr, &semaphore), "make a semaphore of a video frame");

    auto* handle = reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(frame.fence));
    const VkImportSemaphoreWin32HandleInfoKHR imported{.sType = VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_WIN32_HANDLE_INFO_KHR, .pNext = nullptr, .semaphore = semaphore, .flags = 0, .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_D3D12_FENCE_BIT, .handle = handle, .name = nullptr};
    const VkResult result = vk.vkImportSemaphoreWin32HandleKHR(device, &imported);
    if (result != VK_SUCCESS) {
        vk.vkDestroySemaphore(device, semaphore, nullptr);
    }

    Context::check(result, "wait for the fence of a video frame");
    return {.semaphore = semaphore, .timeline = true, .value = frame.fenceValue};
}

void HardwareBuffers::destroy(const Context& context, const Image& image) noexcept {
    const VolkDeviceTable& vk = context.getFunctions();
    vk.vkDestroyImage(context.getDevice(), image.image, nullptr);
    vk.vkFreeMemory(context.getDevice(), image.memory, nullptr);
}

// The compositor of Windows hands the device no fences.
void HardwareBuffers::closeFence(int) noexcept {}

} // namespace haylen::gpu::vulkan
