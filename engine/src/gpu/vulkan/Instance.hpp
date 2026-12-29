#pragma once

#include <cstdint>
#include <mutex>
#include <span>
#include <vector>

#include <volk.h>

#include "gpu/DeviceRequestList.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu::vulkan {

// The Vulkan instance of a device. It opens the Vulkan loader of the system at run time, so nothing of Vulkan is needed to build or start the engine, turns on the extensions that make surfaces of the windows of the platform and the labels of GPU debuggers, and, when the device validates, the validation layers, whose messages become errors of the engine log. The requests of the device add the extensions and the layers they ask for, and the owner of a request that makes the objects of Vulkan makes the instance itself with all of them.
class Instance final {
  public:
    Instance(bool validation, DeviceRequestList& requests);
    ~Instance();
    Instance(const Instance&) = delete;
    Instance& operator=(const Instance&) = delete;

    [[nodiscard]] VkInstance getHandle() const noexcept {
        return handle;
    }

    [[nodiscard]] std::uint32_t getApiVersion() const noexcept {
        return apiVersion;
    }

    [[nodiscard]] bool hasDebugUtils() const noexcept {
        return debugUtils;
    }

    // Whether the loader offers the color spaces of swapchains beyond standard sRGB, such as extended sRGB.
    [[nodiscard]] bool hasSwapchainColorSpaces() const noexcept {
        return swapchainColorSpaces;
    }

    // Makes the Vulkan surface of the window, which the caller destroys with `vkDestroySurfaceKHR`.
    [[nodiscard]] VkSurfaceKHR createSurface(const Surface& surface) const;

    // Makes the Vulkan surface as `createSurface` does, and answers what Vulkan said when the window takes none now.
    [[nodiscard]] VkResult tryCreateSurface(const Surface& surface, VkSurfaceKHR& made) const;

  private:
    static constexpr const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";

    static void openLoader();
    [[nodiscard]] static std::uint32_t chooseApiVersion(std::uint32_t loaderVersion, DeviceRequestList& requests);
    static void addRequested(DeviceRequestList& requests, std::span<const VkExtensionProperties> available, std::vector<const char*>& extensions, std::vector<const char*>& layers);
    [[nodiscard]] static VkResult create(const VkInstanceCreateInfo& info, const DeviceRequest::Vulkan* creator, VkInstance& made);
    static void addName(std::vector<const char*>& names, const char* name);
    [[nodiscard]] static bool hasExtension(std::span<const VkExtensionProperties> available, const char* name);
    [[nodiscard]] static bool hasLayer(const char* name);
    static VKAPI_ATTR VkBool32 VKAPI_CALL report(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types, const VkDebugUtilsMessengerCallbackDataEXT* data, void* user);
    [[nodiscard]] static VkDebugUtilsMessengerCreateInfoEXT describeMessenger() noexcept;

    static std::once_flag loaderOpened;
    static VkResult loaderResult;

    VkInstance handle = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
    std::uint32_t apiVersion = VK_API_VERSION_1_1;
    bool debugUtils = false;
    bool swapchainColorSpaces = false;
};

} // namespace haylen::gpu::vulkan
