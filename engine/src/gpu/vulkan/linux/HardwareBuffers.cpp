#include "gpu/vulkan/HardwareBuffers.hpp"

#include <unistd.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

// Linux hands video frames over as DMA-BUFs with the modifier of their layout and the sync files of their fences, which Vulkan imports by their file descriptors.
std::span<const char* const> HardwareBuffers::getExtensions() noexcept {
    static constexpr std::array<const char*, 6> kExtensions{VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME, VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME, VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME, VK_EXT_IMAGE_DRM_FORMAT_MODIFIER_EXTENSION_NAME, VK_EXT_QUEUE_FAMILY_FOREIGN_EXTENSION_NAME, VK_KHR_EXTERNAL_SEMAPHORE_FD_EXTENSION_NAME};
    return kExtensions;
}

bool HardwareBuffers::needsTimelines() noexcept {
    return false;
}

std::uint8_t HardwareBuffers::getFrameImports() noexcept {
    return static_cast<std::uint8_t>(1U << static_cast<unsigned>(gpu::Device::ExternalFrame::Kind::DmaBuf));
}

std::uint8_t HardwareBuffers::getFrameFormats(bool) noexcept {
    const unsigned rgba = 1U << static_cast<unsigned>(gpu::Device::ExternalFrame::Format::Rgba8);
    const unsigned bgra = 1U << static_cast<unsigned>(gpu::Device::ExternalFrame::Format::Bgra8);
    return static_cast<std::uint8_t>(rgba | bgra);
}

// The producers of Linux hand their DMA-BUFs from outside Vulkan in a layout that keeps their contents, which Vulkan names the general layout.
HardwareBuffers::Acquire HardwareBuffers::getAcquire() noexcept {
    return {.queueFamily = VK_QUEUE_FAMILY_FOREIGN_EXT, .layout = VK_IMAGE_LAYOUT_GENERAL};
}

// Vulkan names the DRM render node of a GPU through `VK_EXT_physical_device_drm`, which a GPU without it lacks.
std::uint64_t HardwareBuffers::getAdapter(const Context& context) {
    const VkPhysicalDevice physicalDevice = context.getPhysicalDevice();
    std::uint32_t count = 0;
    Context::check(vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, nullptr), "list the extensions of the GPU");
    std::vector<VkExtensionProperties> extensions(count);
    Context::check(vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, extensions.data()), "list the extensions of the GPU");
    const bool named = std::ranges::any_of(extensions, [](const VkExtensionProperties& extension) { return std::strcmp(extension.extensionName, VK_EXT_PHYSICAL_DEVICE_DRM_EXTENSION_NAME) == 0; });
    if (!named) {
        return 0;
    }

    VkPhysicalDeviceDrmPropertiesEXT drm{};
    drm.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRM_PROPERTIES_EXT;
    VkPhysicalDeviceProperties2 properties{};
    properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties.pNext = &drm;
    vkGetPhysicalDeviceProperties2(physicalDevice, &properties);
    if (drm.hasRender != VK_TRUE) {
        return 0;
    }

    const auto major = static_cast<std::uint64_t>(drm.renderMajor);
    return (major << 32U) | static_cast<std::uint32_t>(drm.renderMinor);
}

// The frames of Linux present through the swapchain, so the device draws into no buffer of the platform.
std::optional<HardwareBuffers::Image> HardwareBuffers::make(const Context&, VkExtent2D, VkFormat) {
    return std::nullopt;
}

// The DMA-BUF of a producer is read as it is, in one plane at the offset and with the rows of the frame in the layout that its modifier names, which the GPU must sample in one plane of memory.
std::optional<HardwareBuffers::Image> HardwareBuffers::importFrame(const Context& context, const gpu::Device::ExternalFrame& frame, YcbcrConversions&) {
    constexpr std::size_t kMaxModifiers = 64;
    constexpr VkExternalMemoryHandleTypeFlagBits kHandleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
    const VkFormat format = frame.format == gpu::Device::ExternalFrame::Format::Bgra8 ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
    const VkExtent2D extent{static_cast<std::uint32_t>(frame.width), static_cast<std::uint32_t>(frame.height)};
    const VkPhysicalDevice physicalDevice = context.getPhysicalDevice();

    // The modifiers that the GPU samples in the format, of which the GPU names at most as many as the list holds.
    std::array<VkDrmFormatModifierPropertiesEXT, kMaxModifiers> modifiers{};
    VkDrmFormatModifierPropertiesListEXT modifierList{.sType = VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_EXT, .pNext = nullptr, .drmFormatModifierCount = static_cast<std::uint32_t>(modifiers.size()), .pDrmFormatModifierProperties = modifiers.data()};
    VkFormatProperties2 formatFeatures{.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, .pNext = &modifierList, .formatProperties = {}};
    vkGetPhysicalDeviceFormatProperties2(physicalDevice, format, &formatFeatures);
    const std::span<const VkDrmFormatModifierPropertiesEXT> named(modifiers.data(), std::min<std::size_t>(modifierList.drmFormatModifierCount, modifiers.size()));
    const bool samples = std::ranges::any_of(named, [&](const VkDrmFormatModifierPropertiesEXT& entry) { return entry.drmFormatModifier == frame.modifier && entry.drmFormatModifierPlaneCount == 1 && (entry.drmFormatModifierTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0; });
    if (!samples) {
        return std::nullopt;
    }

    const VkPhysicalDeviceImageDrmFormatModifierInfoEXT modifierInfo{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_DRM_FORMAT_MODIFIER_INFO_EXT, .pNext = nullptr, .drmFormatModifier = frame.modifier, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr};
    const VkPhysicalDeviceExternalImageFormatInfo externalInfo{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO, .pNext = &modifierInfo, .handleType = kHandleType};
    const VkPhysicalDeviceImageFormatInfo2 formatInfo{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2, .pNext = &externalInfo, .format = format, .type = VK_IMAGE_TYPE_2D, .tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT, .usage = VK_IMAGE_USAGE_SAMPLED_BIT, .flags = 0};
    VkExternalImageFormatProperties externalProperties{.sType = VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES, .pNext = nullptr, .externalMemoryProperties = {}};
    VkImageFormatProperties2 formatProperties{.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2, .pNext = &externalProperties, .imageFormatProperties = {}};
    if (vkGetPhysicalDeviceImageFormatProperties2(physicalDevice, &formatInfo, &formatProperties) != VK_SUCCESS) {
        return std::nullopt;
    }

    const VkExternalMemoryFeatureFlags importable = externalProperties.externalMemoryProperties.externalMemoryFeatures & VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT;
    const VkExtent3D largest = formatProperties.imageFormatProperties.maxExtent;
    if (importable == 0 || extent.width > largest.width || extent.height > largest.height) {
        return std::nullopt;
    }

    const VolkDeviceTable& vk = context.getFunctions();
    const VkDevice device = context.getDevice();
    const int descriptor = static_cast<int>(frame.handle);
    VkMemoryFdPropertiesKHR descriptorProperties{.sType = VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR, .pNext = nullptr, .memoryTypeBits = 0};
    Context::check(vk.vkGetMemoryFdPropertiesKHR(device, kHandleType, descriptor, &descriptorProperties), "read the DMA-BUF of a video frame");

    Image made{.format = format};
    int copy = -1;
    try {
        const VkSubresourceLayout plane{.offset = frame.offset, .size = 0, .rowPitch = frame.stride, .arrayPitch = 0, .depthPitch = 0};
        const VkImageDrmFormatModifierExplicitCreateInfoEXT layout{.sType = VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT, .pNext = nullptr, .drmFormatModifier = frame.modifier, .drmFormatModifierPlaneCount = 1, .pPlaneLayouts = &plane};
        const VkExternalMemoryImageCreateInfo external{.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, .pNext = &layout, .handleTypes = kHandleType};
        const VkImageCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = &external, .flags = 0, .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = {extent.width, extent.height, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT, .usage = VK_IMAGE_USAGE_SAMPLED_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        Context::check(vk.vkCreateImage(device, &info, nullptr, &made.image), "make an image of the DMA-BUF of a video frame");

        VkMemoryRequirements requirements{};
        vk.vkGetImageMemoryRequirements(device, made.image, &requirements);
        const std::uint32_t memoryTypes = requirements.memoryTypeBits & descriptorProperties.memoryTypeBits;
        if (memoryTypes == 0) {
            vk.vkDestroyImage(device, made.image, nullptr);
            return std::nullopt;
        }

        // The producer keeps its descriptor until the device lets go of the frame, so the memory takes a copy, which Vulkan owns once the import succeeds, and belongs to the image alone.
        copy = dup(descriptor);
        if (copy < 0) {
            throw std::runtime_error("Linux refused a copy of the DMA-BUF of a video frame.");
        }

        const VkImportMemoryFdInfoKHR imported{.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR, .pNext = nullptr, .handleType = kHandleType, .fd = copy};
        const VkMemoryDedicatedAllocateInfo dedicated{.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = &imported, .image = made.image, .buffer = VK_NULL_HANDLE};
        const VkMemoryAllocateInfo allocation{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &dedicated, .allocationSize = requirements.size, .memoryTypeIndex = static_cast<std::uint32_t>(std::countr_zero(memoryTypes))};
        Context::check(vk.vkAllocateMemory(device, &allocation, nullptr, &made.memory), "take the memory of the DMA-BUF of a video frame");
        copy = -1;
        Context::check(vk.vkBindImageMemory(device, made.image, made.memory, 0), "bind the memory of the DMA-BUF of a video frame");
    } catch (...) {
        if (copy >= 0) {
            close(copy);
        }

        vk.vkDestroyImage(device, made.image, nullptr);
        vk.vkFreeMemory(device, made.memory, nullptr);
        throw;
    }

    return made;
}

// The producer keeps its sync file open until the device lets go of the frame, so the semaphore takes a copy, which Vulkan owns once the import succeeds.
HardwareBuffers::Fence HardwareBuffers::importFence(const Context& context, const gpu::Device::ExternalFrame& frame) {
    const VolkDeviceTable& vk = context.getFunctions();
    const VkDevice device = context.getDevice();
    const VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
    VkSemaphore semaphore = VK_NULL_HANDLE;
    Context::check(vk.vkCreateSemaphore(device, &info, nullptr, &semaphore), "make a semaphore of a video frame");

    const int copy = dup(static_cast<int>(frame.fence));
    if (copy < 0) {
        vk.vkDestroySemaphore(device, semaphore, nullptr);
        throw std::runtime_error("Linux refused a copy of the fence of a video frame.");
    }

    const VkImportSemaphoreFdInfoKHR imported{.sType = VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR, .pNext = nullptr, .semaphore = semaphore, .flags = VK_SEMAPHORE_IMPORT_TEMPORARY_BIT, .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT, .fd = copy};
    const VkResult result = vk.vkImportSemaphoreFdKHR(device, &imported);
    if (result != VK_SUCCESS) {
        close(copy);
        vk.vkDestroySemaphore(device, semaphore, nullptr);
    }

    Context::check(result, "wait for the fence of a video frame");
    return {.semaphore = semaphore};
}

void HardwareBuffers::destroy(const Context& context, const Image& image) noexcept {
    const VolkDeviceTable& vk = context.getFunctions();
    vk.vkDestroyImage(context.getDevice(), image.image, nullptr);
    vk.vkFreeMemory(context.getDevice(), image.memory, nullptr);
}

// The compositor of Linux hands the device no fences.
void HardwareBuffers::closeFence(int) noexcept {}

} // namespace haylen::gpu::vulkan
