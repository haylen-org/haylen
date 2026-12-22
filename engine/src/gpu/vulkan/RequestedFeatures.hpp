#pragma once

#include <cstddef>
#include <vector>

#include <volk.h>

#include "gpu/DeviceRequestList.hpp"

namespace haylen::gpu::vulkan {

// The features of the device that the requests of the device ask for, as the structs of Vulkan that hold them. It checks each struct against what the GPU offers and refuses a request that asks for a feature that the GPU lacks, then turns on the features of the others in the chain of structs that makes the device: a struct of a type that the chain holds adds its features to it, and any other joins the end of the chain.
class RequestedFeatures final {
  public:
    RequestedFeatures(VkPhysicalDevice physicalDevice, DeviceRequestList& requests);

    // Turns on the requested features in the chain that starts at the struct, which must outlive the creation of the device as this object does.
    void apply(VkPhysicalDeviceFeatures2& enabled);

  private:
    // Whether the bytes hold a struct of features of Vulkan: its type, its next pointer and whole features after them.
    [[nodiscard]] static bool isFeatureStruct(const std::vector<std::byte>& bytes) noexcept;

    // Whether the GPU offers every feature that the struct turns on.
    [[nodiscard]] static bool isOffered(VkPhysicalDevice physicalDevice, const std::vector<std::byte>& bytes);

    // Turns on in the target every feature that the source turns on, for two structs of one type.
    static void addFeatures(void* target, const std::vector<std::byte>& source) noexcept;

    [[nodiscard]] static VkStructureType getType(const std::vector<std::byte>& bytes) noexcept;

    // The struct of the features of a feature struct, which follows its type and its next pointer.
    static constexpr std::size_t kHeader = sizeof(VkBaseOutStructure);

    std::vector<std::vector<std::byte>> structs;
};

} // namespace haylen::gpu::vulkan
