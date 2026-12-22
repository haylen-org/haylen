#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace haylen::gpu {

// What a runtime that draws with the GPU device asks of it before the device exists, such as the XR runtime of the system, which composes the images that the device draws on the same GPU: the GPU it draws with, the oldest version of the graphics API it takes and, on Vulkan, the instance and the device that the runtime makes itself, so they hold the extensions it needs. A device that cannot meet them throws `std::runtime_error` with the sentence that names the runtime, so the platform tries the next graphics API.
struct DeviceRequirements {
    // A version of a graphics API: the feature level of Direct3D, such as 11.0, the version of OpenGL or OpenGL ES, such as 4.5, or the version of Vulkan, such as 1.1.
    struct Version {
        int major = 0;
        int minor = 0;

        friend constexpr auto operator<=>(const Version&, const Version&) noexcept = default;
    };

    // The calls of a runtime that makes the objects of Vulkan of the device, each with the types of Vulkan behind its pointers: the creation of an instance takes a `VkInstanceCreateInfo` and the `vkGetInstanceProcAddr` of the loader and writes the `VkInstance`, the GPU of an instance is its `VkPhysicalDevice`, and the creation of a device takes the `VkPhysicalDevice`, a `VkDeviceCreateInfo` and `vkGetInstanceProcAddr` and writes the `VkDevice`. The creations return the `VkResult` of Vulkan and throw `std::runtime_error` with a clear sentence when the runtime itself fails.
    struct Vulkan {
        // A function of Vulkan without its type, such as `vkGetInstanceProcAddr`, which the runtime casts back to its type.
        using Function = void (*)();

        std::function<std::int32_t(const void* info, Function getInstanceProcAddress, void** instance)> createInstance;
        std::function<void*(void* instance)> getPhysicalDevice;
        std::function<std::int32_t(void* physicalDevice, const void* info, Function getInstanceProcAddress, void** device)> createDevice;
    };

    // The name of the runtime that the sentences of the errors of the device give, such as `The OpenXR runtime`.
    std::string owner{};

    // The oldest version of the graphics API that the runtime takes.
    Version oldest{};

    // The locally unique identifier of the adapter of DXGI that the runtime composes with, which the devices of Direct3D draw with alone.
    std::optional<std::uint64_t> adapter{};

    // The calls that make the objects of a Vulkan device, which only the Vulkan device reads.
    std::optional<Vulkan> vulkan{};
};

} // namespace haylen::gpu
