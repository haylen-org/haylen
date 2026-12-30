#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include <volk.h>

#include "gpu/DeviceRequestList.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/gpu/SurfaceKind.hpp"

namespace haylen::gpu::vulkan {

// The Vulkan instance of a device. It opens the Vulkan loader of the system at run time, so nothing of Vulkan is needed to build or start the engine, turns on the extensions that make surfaces of the windows of the platform and the labels of GPU debuggers, and, when the device validates, the validation layers, whose messages become errors of the engine log. The requests of the device add the extensions and the layers they ask for, and the owner of a request that makes the objects of Vulkan makes the instance itself with all of them.
class Instance final {
  public:
    // What the device asks of the instance: the validation layers, the kind of window that the device draws into, or none for a device without one, and whether the instance turns on the extensions of windows, which tests turn off to run as on a driver that lacks them.
    struct Options {
        bool validation = false;
        std::optional<SurfaceKind> window{};
        bool windowExtensions = true;
    };

    // Throws `std::runtime_error` when Vulkan cannot start on this machine or its driver draws into no window of the kind, before it makes anything of Vulkan.
    Instance(const Options& options, DeviceRequestList& requests);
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

    // Makes the Vulkan surface of the window, which the caller destroys with `vkDestroySurfaceKHR`. Throws `std::runtime_error` for a window of a kind that the driver draws into none of.
    [[nodiscard]] VkSurfaceKHR createSurface(const Surface& surface) const;

    // Makes the Vulkan surface as `createSurface` does, and answers what Vulkan said when the window takes none now.
    [[nodiscard]] VkResult tryCreateSurface(const Surface& surface, VkSurfaceKHR& made) const;

  private:
    // The extension that makes the surfaces of one kind of window, with the words that name such a window to a person.
    struct WindowExtension {
        SurfaceKind kind = SurfaceKind::MetalLayer;
        const char* name = nullptr;
        const char* window = nullptr;
    };

    static constexpr const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";

    static void openLoader();
    [[nodiscard]] static std::span<const WindowExtension> getWindowExtensions() noexcept;
    void requireWindow(SurfaceKind kind) const;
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

    // The kinds of windows whose extensions the instance turned on.
    std::vector<SurfaceKind> windowKinds;
};

} // namespace haylen::gpu::vulkan
