#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace haylen::gpu {

// What one owner asks of the GPU device before the device exists, such as the XR runtime of the system, which composes the images that the device draws on the same GPU, or a plugin of an upscaler that needs extensions of Vulkan. Each graphics API reads the parts it has and ignores the others. A device that cannot meet a required request throws `std::runtime_error` with a sentence that names its owner, so the platform tries the next graphics API of the app, and a device that cannot meet an optional request starts without any part of it and calls `onDeclined` with the reason.
struct DeviceRequest {
    // A version of a graphics API: the feature level of Direct3D, such as 11.0, the version of OpenGL or OpenGL ES, such as 4.5, or the version of Vulkan, such as 1.1.
    struct Version {
        int major = 0;
        int minor = 0;

        friend constexpr auto operator<=>(const Version&, const Version&) noexcept = default;
    };

    // What the request asks of Vulkan: the extensions of the instance and of the device and the layers of the instance by their names, the features of the device as the bytes of their structs of Vulkan, each with its `sType`, a null `pNext` and `VK_TRUE` in every feature it needs, such as a `VkPhysicalDeviceVulkan12Features`, and the calls of an owner that makes the objects of Vulkan of the device itself, each with the types of Vulkan behind its pointers: the creation of an instance takes a `VkInstanceCreateInfo` and the `vkGetInstanceProcAddr` of the loader and writes the `VkInstance`, the GPU of an instance is its `VkPhysicalDevice`, and the creation of a device takes the `VkPhysicalDevice`, a `VkDeviceCreateInfo` and `vkGetInstanceProcAddr` and writes the `VkDevice`. The creations return the `VkResult` of Vulkan and throw `std::runtime_error` with a clear sentence when the owner itself fails. One request of a device alone makes its objects.
    struct Vulkan {
        // A function of Vulkan without its type, such as `vkGetInstanceProcAddr`, which the owner casts back to its type.
        using Function = void (*)();

        std::vector<std::string> instanceExtensions{};
        std::vector<std::string> deviceExtensions{};
        std::vector<std::string> layers{};
        std::vector<std::vector<std::byte>> features{};
        std::function<std::int32_t(const void* info, Function getInstanceProcAddress, void** instance)> createInstance{};
        std::function<void*(void* instance)> getPhysicalDevice{};
        std::function<std::int32_t(void* physicalDevice, const void* info, Function getInstanceProcAddress, void** device)> createDevice{};

        // Whether the owner makes any of the objects of Vulkan of the device.
        [[nodiscard]] bool makesObjects() const noexcept {
            return createInstance || getPhysicalDevice || createDevice;
        }
    };

    // The name of the owner that the sentences of the errors give, such as `The OpenXR runtime`.
    std::string owner{};

    // Whether the device starts only with everything the request asks, so a graphics API that cannot meet it gives way to the next one.
    bool required = true;

    // The oldest version of the graphics API that the owner takes.
    Version oldest{};

    // The locally unique identifier of the adapter of DXGI that the owner draws with, which the devices of Direct3D draw with alone.
    std::optional<std::uint64_t> adapter{};

    // The libraries that the platform loads before it makes the device, by their names without the extension of the system, such as a library that hooks the graphics API, which the folders of the libraries of the app hold.
    std::vector<std::string> libraries{};

    // What the request asks of Vulkan, which only the Vulkan device reads.
    std::optional<Vulkan> vulkan{};

    // The features of WebGPU that the device asks of its adapter, by the values of `WGPUFeatureName`, which only the WebGPU device reads.
    std::vector<std::uint32_t> webGpuFeatures{};

    // Called by a device that starts without the optional request, with the sentence that says why.
    std::function<void(const std::string& reason)> onDeclined{};
};

} // namespace haylen::gpu
