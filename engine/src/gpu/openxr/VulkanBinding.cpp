#include "gpu/openxr/VulkanBinding.hpp"

#include <volk.h>

#include <openxr/openxr_platform.h>

#include <bit>
#include <string>

namespace haylen::gpu::openxr {

Api VulkanBinding::getApi() const noexcept {
    return Api::Vulkan;
}

const char* VulkanBinding::getExtension() const noexcept {
    return XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME;
}

// The runtime makes the instance and the device of Vulkan from what the device asks for, adding the extensions that it composes with, and names the GPU of its headset, so the hooks keep the instance and the system of OpenXR.
DeviceRequirements VulkanBinding::require(XrInstance instance, XrSystemId system) {
    const auto getRequirements = load<PFN_xrGetVulkanGraphicsRequirements2KHR>(instance, "xrGetVulkanGraphicsRequirements2KHR");
    XrGraphicsRequirementsVulkan2KHR needs{.type = XR_TYPE_GRAPHICS_REQUIREMENTS_VULKAN2_KHR, .next = nullptr, .minApiVersionSupported = 0, .maxApiVersionSupported = 0};
    Results::check(getRequirements(instance, system, &needs), "tell the version of Vulkan that it takes");

    const auto createInstance = load<PFN_xrCreateVulkanInstanceKHR>(instance, "xrCreateVulkanInstanceKHR");
    const auto getPhysicalDevice = load<PFN_xrGetVulkanGraphicsDevice2KHR>(instance, "xrGetVulkanGraphicsDevice2KHR");
    const auto createDevice = load<PFN_xrCreateVulkanDeviceKHR>(instance, "xrCreateVulkanDeviceKHR");
    DeviceRequirements requirements{.owner = std::string(kOwner), .oldest = toVersion(needs.minApiVersionSupported)};
    DeviceRequirements::Vulkan& vulkan = requirements.vulkan.emplace();
    // clang-format off
    vulkan.createInstance = [instance, system, createInstance](const void* info, DeviceRequirements::Vulkan::Function getInstanceProcAddress, void** made) {
        const XrVulkanInstanceCreateInfoKHR create{
            .type = XR_TYPE_VULKAN_INSTANCE_CREATE_INFO_KHR,
            .next = nullptr,
            .systemId = system,
            .createFlags = 0,
            .pfnGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(getInstanceProcAddress),
            .vulkanCreateInfo = static_cast<const VkInstanceCreateInfo*>(info),
            .vulkanAllocator = nullptr,
        };
        VkResult result = VK_SUCCESS;
        Results::check(createInstance(instance, &create, reinterpret_cast<VkInstance*>(made), &result), "make the Vulkan instance of the app");
        return static_cast<std::int32_t>(result);
    };
    vulkan.getPhysicalDevice = [instance, system, getPhysicalDevice](void* vulkanInstance) {
        const XrVulkanGraphicsDeviceGetInfoKHR info{.type = XR_TYPE_VULKAN_GRAPHICS_DEVICE_GET_INFO_KHR, .next = nullptr, .systemId = system, .vulkanInstance = static_cast<VkInstance>(vulkanInstance)};
        VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
        Results::check(getPhysicalDevice(instance, &info, &physicalDevice), "name the GPU of its headset");
        return static_cast<void*>(physicalDevice);
    };
    vulkan.createDevice = [instance, system, createDevice](void* physicalDevice, const void* info, DeviceRequirements::Vulkan::Function getInstanceProcAddress, void** made) {
        const XrVulkanDeviceCreateInfoKHR create{
            .type = XR_TYPE_VULKAN_DEVICE_CREATE_INFO_KHR,
            .next = nullptr,
            .systemId = system,
            .createFlags = 0,
            .pfnGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(getInstanceProcAddress),
            .vulkanPhysicalDevice = static_cast<VkPhysicalDevice>(physicalDevice),
            .vulkanCreateInfo = static_cast<const VkDeviceCreateInfo*>(info),
            .vulkanAllocator = nullptr,
        };
        VkResult result = VK_SUCCESS;
        Results::check(createDevice(instance, &create, reinterpret_cast<VkDevice*>(made), &result), "make the Vulkan device of the app");
        return static_cast<std::int32_t>(result);
    };
    // clang-format on
    return requirements;
}

XrSession VulkanBinding::createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) {
    const XrGraphicsBindingVulkan2KHR binding{
        .type = XR_TYPE_GRAPHICS_BINDING_VULKAN2_KHR,
        .next = next,
        .instance = toPointer<VkInstance>(handles.instance),
        .physicalDevice = toPointer<VkPhysicalDevice>(handles.physicalDevice),
        .device = toPointer<VkDevice>(handles.device),
        .queueFamilyIndex = handles.queueFamily,
        .queueIndex = handles.queueIndex,
    };
    return create(instance, system, &binding);
}

std::int64_t VulkanBinding::toFormat(Device::PixelFormat format) const noexcept {
    switch (format) {
    case Device::PixelFormat::Rgba8Srgb:
        return VK_FORMAT_R8G8B8A8_SRGB;
    case Device::PixelFormat::Rgba16Float:
        return VK_FORMAT_R16G16B16A16_SFLOAT;
    default:
        return 0;
    }
}

std::vector<std::uint64_t> VulkanBinding::readImages(XrSwapchain swapchain) {
    const std::vector<XrSwapchainImageVulkan2KHR> images = enumerate<XrSwapchainImageVulkan2KHR>(swapchain, XR_TYPE_SWAPCHAIN_IMAGE_VULKAN2_KHR);
    std::vector<std::uint64_t> handles;
    handles.reserve(images.size());
    for (const XrSwapchainImageVulkan2KHR& image : images) {
        handles.push_back(std::bit_cast<std::uint64_t>(image.image));
    }

    return handles;
}

const char* VulkanBinding::getFoveationExtension() const noexcept {
    return XR_FB_FOVEATION_VULKAN_EXTENSION_NAME;
}

// Each image of the swapchain chains the struct that receives its map of density.
std::vector<std::uint64_t> VulkanBinding::readFoveation(XrSwapchain swapchain) {
    std::uint32_t count = 0;
    Results::check(xrEnumerateSwapchainImages(swapchain, 0, &count, nullptr), "count the images of a swapchain");
    std::vector<XrSwapchainImageFoveationVulkanFB> maps(count, XrSwapchainImageFoveationVulkanFB{.type = XR_TYPE_SWAPCHAIN_IMAGE_FOVEATION_VULKAN_FB, .next = nullptr, .image = VK_NULL_HANDLE, .width = 0, .height = 0});
    std::vector<XrSwapchainImageVulkan2KHR> images(count, XrSwapchainImageVulkan2KHR{.type = XR_TYPE_SWAPCHAIN_IMAGE_VULKAN2_KHR, .next = nullptr, .image = VK_NULL_HANDLE});
    for (std::uint32_t index = 0; index < count; ++index) {
        images[index].next = &maps[index];
    }

    Results::check(xrEnumerateSwapchainImages(swapchain, count, &count, reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())), "list the maps of the foveation of a swapchain");
    std::vector<std::uint64_t> handles;
    handles.reserve(maps.size());
    for (const XrSwapchainImageFoveationVulkanFB& map : maps) {
        handles.push_back(std::bit_cast<std::uint64_t>(map.image));
    }

    return handles;
}

} // namespace haylen::gpu::openxr
