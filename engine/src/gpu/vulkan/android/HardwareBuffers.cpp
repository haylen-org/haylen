#include "gpu/vulkan/HardwareBuffers.hpp"

#include <android/hardware_buffer.h>
#include <unistd.h>

#include <array>
#include <bit>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

std::span<const char* const> HardwareBuffers::getExtensions() noexcept {
    static constexpr std::array<const char*, 3> kExtensions{VK_ANDROID_EXTERNAL_MEMORY_ANDROID_HARDWARE_BUFFER_EXTENSION_NAME, VK_EXT_QUEUE_FAMILY_FOREIGN_EXTENSION_NAME, VK_KHR_EXTERNAL_SEMAPHORE_FD_EXTENSION_NAME};
    return kExtensions;
}

bool HardwareBuffers::needsTimelines() noexcept {
    return false;
}

std::uint8_t HardwareBuffers::getFrameImports() noexcept {
    return static_cast<std::uint8_t>(1U << static_cast<unsigned>(gpu::Device::ExternalFrame::Kind::HardwareBuffer));
}

std::uint8_t HardwareBuffers::getFrameFormats(bool conversions) noexcept {
    const unsigned colors = 1U << static_cast<unsigned>(gpu::Device::ExternalFrame::Format::Rgba8);
    const unsigned video = (1U << static_cast<unsigned>(gpu::Device::ExternalFrame::Format::Nv12)) | (1U << static_cast<unsigned>(gpu::Device::ExternalFrame::Format::P010));
    return static_cast<std::uint8_t>(conversions ? colors | video : colors);
}

// Android hands its buffers from a queue outside Vulkan, whose contents the device keeps by taking them in an undefined layout, as Vulkan allows for the buffers of Android.
HardwareBuffers::Acquire HardwareBuffers::getAcquire() noexcept {
    return {.queueFamily = VK_QUEUE_FAMILY_FOREIGN_EXT, .layout = VK_IMAGE_LAYOUT_UNDEFINED};
}

// The buffer takes the color format of the swapchain, which the formats of `AHardwareBuffer` hold for the formats that Android gives the surfaces of windows.
std::uint64_t HardwareBuffers::getAdapter(const Context&) {
    return 0;
}

std::optional<HardwareBuffers::Image> HardwareBuffers::make(const Context& context, VkExtent2D extent, VkFormat format) {
    std::uint32_t bufferFormat = 0;
    switch (format) {
    case VK_FORMAT_R8G8B8A8_UNORM:
        bufferFormat = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
        break;
    case VK_FORMAT_R16G16B16A16_SFLOAT:
        bufferFormat = AHARDWAREBUFFER_FORMAT_R16G16B16A16_FLOAT;
        break;
    case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
        bufferFormat = AHARDWAREBUFFER_FORMAT_R10G10B10A2_UNORM;
        break;
    default:
        return std::nullopt;
    }

    const AHardwareBuffer_Desc description{.width = extent.width, .height = extent.height, .layers = 1, .format = bufferFormat, .usage = AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY, .stride = 0, .rfu0 = 0, .rfu1 = 0};
    AHardwareBuffer* buffer = nullptr;
    if (AHardwareBuffer_allocate(&description, &buffer) != 0) {
        throw std::runtime_error(std::format("Android refused a buffer of {} by {} pixels for the frames that move native views with the window.", extent.width, extent.height));
    }

    Image made{.buffer = buffer, .format = VK_FORMAT_R8G8B8A8_UNORM};
    try {
        const VolkDeviceTable& vk = context.getFunctions();
        const VkDevice device = context.getDevice();
        VkAndroidHardwareBufferFormatPropertiesANDROID formatProperties{.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID, .pNext = nullptr, .format = VK_FORMAT_UNDEFINED, .externalFormat = 0, .formatFeatures = 0, .samplerYcbcrConversionComponents = {}, .suggestedYcbcrModel = VK_SAMPLER_YCBCR_MODEL_CONVERSION_RGB_IDENTITY, .suggestedYcbcrRange = VK_SAMPLER_YCBCR_RANGE_ITU_FULL, .suggestedXChromaOffset = VK_CHROMA_LOCATION_COSITED_EVEN, .suggestedYChromaOffset = VK_CHROMA_LOCATION_COSITED_EVEN};
        VkAndroidHardwareBufferPropertiesANDROID properties{.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID, .pNext = &formatProperties, .allocationSize = 0, .memoryTypeBits = 0};
        Context::check(vk.vkGetAndroidHardwareBufferPropertiesANDROID(device, buffer, &properties), "read a buffer of the window");

        const VkExternalMemoryImageCreateInfo external{.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, .pNext = nullptr, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID};
        const VkImageCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = &external, .flags = 0, .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = {extent.width, extent.height, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        Context::check(vk.vkCreateImage(device, &info, nullptr, &made.image), "make an image of a buffer of the window");

        // The memory of the buffer belongs to the image alone, as Vulkan asks of every imported buffer of Android.
        const VkImportAndroidHardwareBufferInfoANDROID imported{.sType = VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID, .pNext = nullptr, .buffer = buffer};
        const VkMemoryDedicatedAllocateInfo dedicated{.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = &imported, .image = made.image, .buffer = VK_NULL_HANDLE};
        const VkMemoryAllocateInfo allocation{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &dedicated, .allocationSize = properties.allocationSize, .memoryTypeIndex = static_cast<std::uint32_t>(std::countr_zero(properties.memoryTypeBits))};
        Context::check(vk.vkAllocateMemory(device, &allocation, nullptr, &made.memory), "take the memory of a buffer of the window");
        Context::check(vk.vkBindImageMemory(device, made.image, made.memory, 0), "bind the memory of a buffer of the window");
    } catch (...) {
        destroy(context, made);
        throw;
    }

    return made;
}

// The buffer of a producer, such as a frame that a plugin drew or a frame of the camera, is read as it is, so its size and its format must be those of the frame: colors that Vulkan reads as `R8G8B8A8_UNORM`, or the 8-bit and 10-bit video in planes of YCbCr of Android, through the format of the driver where Vulkan names none. Its conversion takes the matrix and the range that the producer names for the frame, and the ones that the driver suggests for the buffer where the producer names none, with the places of chroma and the order of the components that the driver suggests.
std::optional<HardwareBuffers::Image> HardwareBuffers::importFrame(const Context& context, const gpu::Device::ExternalFrame& frame, YcbcrConversions& conversions) {
    auto* buffer = reinterpret_cast<AHardwareBuffer*>(static_cast<std::uintptr_t>(frame.handle));
    const VkExtent2D extent{static_cast<std::uint32_t>(frame.width), static_cast<std::uint32_t>(frame.height)};
    AHardwareBuffer_Desc held{};
    AHardwareBuffer_describe(buffer, &held);
    if (held.width != extent.width || held.height != extent.height || held.layers != 1 || (held.usage & AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE) == 0) {
        return std::nullopt;
    }

    const bool video = frame.format == gpu::Device::ExternalFrame::Format::Nv12 || frame.format == gpu::Device::ExternalFrame::Format::P010;
    const std::uint32_t videoFormat = frame.format == gpu::Device::ExternalFrame::Format::P010 ? AHARDWAREBUFFER_FORMAT_YCbCr_P010 : AHARDWAREBUFFER_FORMAT_Y8Cb8Cr8_420;
    if (video && held.format != videoFormat) {
        return std::nullopt;
    }

    const VolkDeviceTable& vk = context.getFunctions();
    const VkDevice device = context.getDevice();
    VkAndroidHardwareBufferFormatPropertiesANDROID formatProperties{.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID, .pNext = nullptr, .format = VK_FORMAT_UNDEFINED, .externalFormat = 0, .formatFeatures = 0, .samplerYcbcrConversionComponents = {}, .suggestedYcbcrModel = VK_SAMPLER_YCBCR_MODEL_CONVERSION_RGB_IDENTITY, .suggestedYcbcrRange = VK_SAMPLER_YCBCR_RANGE_ITU_FULL, .suggestedXChromaOffset = VK_CHROMA_LOCATION_COSITED_EVEN, .suggestedYChromaOffset = VK_CHROMA_LOCATION_COSITED_EVEN};
    VkAndroidHardwareBufferPropertiesANDROID properties{.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID, .pNext = &formatProperties, .allocationSize = 0, .memoryTypeBits = 0};
    Context::check(vk.vkGetAndroidHardwareBufferPropertiesANDROID(device, buffer, &properties), "read a buffer of a video frame");
    const bool sampled = (formatProperties.formatFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0;
    if (!sampled || (!video && formatProperties.format != VK_FORMAT_R8G8B8A8_UNORM)) {
        return std::nullopt;
    }

    Image made{.buffer = buffer, .format = formatProperties.format};
    const std::uint64_t driverFormat = formatProperties.format == VK_FORMAT_UNDEFINED ? formatProperties.externalFormat : 0;
    const VkExternalFormatANDROID externalFormat{.sType = VK_STRUCTURE_TYPE_EXTERNAL_FORMAT_ANDROID, .pNext = nullptr, .externalFormat = driverFormat};
    if (video) {
        const VkComponentMapping& components = formatProperties.samplerYcbcrConversionComponents;
        const bool linear = (formatProperties.formatFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_YCBCR_CONVERSION_LINEAR_FILTER_BIT) != 0;
        const YcbcrConversions::Settings settings{
            .format = formatProperties.format,
            .externalFormat = driverFormat,
            .model = frame.matrix ? YcbcrConversions::toModel(*frame.matrix) : formatProperties.suggestedYcbcrModel,
            .range = frame.range ? YcbcrConversions::toRange(*frame.range) : formatProperties.suggestedYcbcrRange,
            .components = {components.r, components.g, components.b, components.a},
            .xChromaOffset = formatProperties.suggestedXChromaOffset,
            .yChromaOffset = formatProperties.suggestedYChromaOffset,
            .filter = linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
        };
        made.conversion = conversions.get(settings, driverFormat != 0 ? &externalFormat : nullptr);
    }

    try {
        const VkExternalMemoryImageCreateInfo external{.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, .pNext = driverFormat != 0 ? &externalFormat : nullptr, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID};
        const VkImageCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = &external, .flags = 0, .imageType = VK_IMAGE_TYPE_2D, .format = made.format, .extent = {extent.width, extent.height, 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = VK_IMAGE_USAGE_SAMPLED_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        Context::check(vk.vkCreateImage(device, &info, nullptr, &made.image), "make an image of a buffer of a video frame");

        // The memory of the buffer belongs to the image alone and holds a reference of the buffer until it is freed, as Vulkan does for every imported buffer of Android.
        const VkImportAndroidHardwareBufferInfoANDROID imported{.sType = VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID, .pNext = nullptr, .buffer = buffer};
        const VkMemoryDedicatedAllocateInfo dedicated{.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = &imported, .image = made.image, .buffer = VK_NULL_HANDLE};
        const VkMemoryAllocateInfo allocation{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &dedicated, .allocationSize = properties.allocationSize, .memoryTypeIndex = static_cast<std::uint32_t>(std::countr_zero(properties.memoryTypeBits))};
        Context::check(vk.vkAllocateMemory(device, &allocation, nullptr, &made.memory), "take the memory of a buffer of a video frame");
        Context::check(vk.vkBindImageMemory(device, made.image, made.memory, 0), "bind the memory of a buffer of a video frame");
    } catch (...) {
        vk.vkDestroyImage(device, made.image, nullptr);
        vk.vkFreeMemory(device, made.memory, nullptr);
        throw;
    }

    return made;
}

// The producer keeps its fence open until the device lets go of the frame, so the semaphore takes a copy, which Vulkan owns once the import succeeds.
HardwareBuffers::Fence HardwareBuffers::importFence(const Context& context, const gpu::Device::ExternalFrame& frame) {
    const VolkDeviceTable& vk = context.getFunctions();
    const VkDevice device = context.getDevice();
    const VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
    VkSemaphore semaphore = VK_NULL_HANDLE;
    Context::check(vk.vkCreateSemaphore(device, &info, nullptr, &semaphore), "make a semaphore of a video frame");

    const int copy = dup(static_cast<int>(frame.fence));
    if (copy < 0) {
        vk.vkDestroySemaphore(device, semaphore, nullptr);
        throw std::runtime_error("Android refused a copy of the fence of a video frame.");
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
    AHardwareBuffer_release(static_cast<AHardwareBuffer*>(image.buffer));
}

void HardwareBuffers::closeFence(int fence) noexcept {
    if (fence >= 0) {
        close(fence);
    }
}

} // namespace haylen::gpu::vulkan
