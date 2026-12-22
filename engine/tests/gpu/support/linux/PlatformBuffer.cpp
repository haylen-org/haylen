#include "gpu/support/PlatformBuffer.hpp"

#include <unistd.h>

#include <volk.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>

namespace haylen::test {

class PlatformBuffer::Native final {
  public:
    static constexpr std::uint64_t kLinear = 0;

    explicit Native(const gpu::NativeHandles& handles) : device(reinterpret_cast<VkDevice>(static_cast<std::uintptr_t>(handles.device))), physicalDevice(reinterpret_cast<VkPhysicalDevice>(static_cast<std::uintptr_t>(handles.physicalDevice))) {
        volkLoadDeviceTable(&vk, device);
    }

    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    ~Native() {
        if (descriptor >= 0) {
            close(descriptor);
        }

        vk.vkDestroyImage(device, image, nullptr);
        vk.vkFreeMemory(device, memory, nullptr);
    }

    VolkDeviceTable vk{};
    VkDevice device = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkSubresourceLayout plane{};
    int descriptor = -1;

    [[nodiscard]] static std::uint8_t toByte(float value) noexcept {
        return static_cast<std::uint8_t>(std::lround(value * 255.0F));
    }

    // The first memory type of the image that the test writes from the processor without flushing.
    [[nodiscard]] std::uint32_t findHostMemory(std::uint32_t types) const {
        constexpr VkMemoryPropertyFlags kHost = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        VkPhysicalDeviceMemoryProperties properties{};
        vkGetPhysicalDeviceMemoryProperties(physicalDevice, &properties);
        for (std::uint32_t index = 0; index < properties.memoryTypeCount; ++index) {
            const bool allowed = (types & (1U << index)) != 0;
            if (allowed && (properties.memoryTypes[index].propertyFlags & kHost) == kHost) {
                return index;
            }
        }

        throw std::runtime_error("The GPU of the test writes no DMA-BUF from the processor.");
    }

    static void check(VkResult result, const char* message) {
        if (result != VK_SUCCESS) {
            throw std::runtime_error(message);
        }
    }
};

// The DMA-BUF is the memory of a linear image that the device of the test exports and the processor fills, as a decoder of video hands its frames over, without a fence, since the processor wrote it before the frame exists.
PlatformBuffer::PlatformBuffer(const gpu::Device& importer, gpu::Device::ExternalFrame::Kind kind, int width, int height, math::Color color) : bufferKind(kind), bufferWidth(width), bufferHeight(height) {
    const gpu::NativeHandles handles = importer.getNativeHandles();
    if (kind != gpu::Device::ExternalFrame::Kind::DmaBuf || handles.api != gpu::Api::Vulkan) {
        throw std::runtime_error("The GPU tests make only DMA-BUFs of Vulkan on Linux.");
    }

    native = std::make_unique<Native>(handles);
    const VolkDeviceTable& vk = native->vk;
    const VkDevice device = native->device;
    const std::uint64_t linear = Native::kLinear;
    const VkImageDrmFormatModifierListCreateInfoEXT modifiers{.sType = VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT, .pNext = nullptr, .drmFormatModifierCount = 1, .pDrmFormatModifiers = &linear};
    const VkExternalMemoryImageCreateInfo external{.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, .pNext = &modifiers, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT};
    const VkImageCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = &external, .flags = 0, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), 1}, .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT, .usage = VK_IMAGE_USAGE_SAMPLED_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr, .initialLayout = VK_IMAGE_LAYOUT_PREINITIALIZED};
    Native::check(vk.vkCreateImage(device, &info, nullptr, &native->image), "Vulkan made no linear image for the DMA-BUF of the test.");

    VkMemoryRequirements requirements{};
    vk.vkGetImageMemoryRequirements(device, native->image, &requirements);
    const VkExportMemoryAllocateInfo exported{.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, .pNext = nullptr, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT};
    const VkMemoryDedicatedAllocateInfo dedicated{.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = &exported, .image = native->image, .buffer = VK_NULL_HANDLE};
    const VkMemoryAllocateInfo allocation{.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &dedicated, .allocationSize = requirements.size, .memoryTypeIndex = native->findHostMemory(requirements.memoryTypeBits)};
    Native::check(vk.vkAllocateMemory(device, &allocation, nullptr, &native->memory), "Vulkan gave no memory to the DMA-BUF of the test.");
    Native::check(vk.vkBindImageMemory(device, native->image, native->memory, 0), "Vulkan bound no memory to the DMA-BUF of the test.");

    const VkImageSubresource subresource{.aspectMask = VK_IMAGE_ASPECT_MEMORY_PLANE_0_BIT_EXT, .mipLevel = 0, .arrayLayer = 0};
    vk.vkGetImageSubresourceLayout(device, native->image, &subresource, &native->plane);

    // The rows start at the pitch that the GPU chose for the linear layout.
    void* mapped = nullptr;
    Native::check(vk.vkMapMemory(device, native->memory, 0, VK_WHOLE_SIZE, 0, &mapped), "Vulkan mapped no memory of the DMA-BUF of the test.");
    const std::array<std::uint8_t, 4> texel{Native::toByte(color.r), Native::toByte(color.g), Native::toByte(color.b), Native::toByte(color.a)};
    auto* bytes = static_cast<std::byte*>(mapped);
    for (int row = 0; row < height; ++row) {
        std::byte* line = bytes + native->plane.offset + (static_cast<std::size_t>(row) * native->plane.rowPitch);
        for (int column = 0; column < width; ++column) {
            std::memcpy(line + (static_cast<std::size_t>(column) * texel.size()), texel.data(), texel.size());
        }
    }

    vk.vkUnmapMemory(device, native->memory);
    const VkMemoryGetFdInfoKHR request{.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR, .pNext = nullptr, .memory = native->memory, .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT};
    Native::check(vk.vkGetMemoryFdKHR(device, &request, &native->descriptor), "Vulkan exported no DMA-BUF for the test.");
}

PlatformBuffer::~PlatformBuffer() = default;

// The test keeps its descriptor open while the frame lives, as a producer that hands its DMA-BUFs to the engine does.
gpu::Device::ExternalFrame PlatformBuffer::makeFrame() {
    return {.kind = bufferKind, .handle = static_cast<std::uint64_t>(native->descriptor), .width = bufferWidth, .height = bufferHeight, .format = gpu::Device::ExternalFrame::Format::Rgba8, .stride = static_cast<std::uint32_t>(native->plane.rowPitch), .offset = static_cast<std::uint32_t>(native->plane.offset), .modifier = Native::kLinear, .release = [this]() { ++releases; }};
}

} // namespace haylen::test
