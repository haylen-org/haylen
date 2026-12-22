#include "gpu/vulkan/RequestedFeatures.hpp"

#include <algorithm>
#include <cstring>
#include <format>

namespace haylen::gpu::vulkan {

// A request whose structs are malformed or ask for a feature that the GPU lacks is refused as a whole, so an optional one turns on none of its features.
RequestedFeatures::RequestedFeatures(VkPhysicalDevice physicalDevice, DeviceRequestList& requests) {
    for (std::size_t index = 0; index < requests.size(); ++index) {
        const DeviceRequest& request = requests.get(index);
        if (!requests.isActive(index) || !request.vulkan) {
            continue;
        }

        const std::vector<std::vector<std::byte>>& features = request.vulkan->features;
        if (!std::ranges::all_of(features, &RequestedFeatures::isFeatureStruct)) {
            requests.refuse(index, std::format("{} asks for features of Vulkan in a struct that is no struct of features of Vulkan.", request.owner));
            continue;
        }

        if (!std::ranges::all_of(features, [physicalDevice](const std::vector<std::byte>& bytes) { return isOffered(physicalDevice, bytes); })) {
            requests.refuse(index, std::format("{} needs a feature of Vulkan that this GPU does not offer.", request.owner));
            continue;
        }

        for (const std::vector<std::byte>& bytes : features) {
            const auto same = std::ranges::find(structs, getType(bytes), &RequestedFeatures::getType);
            if (same == structs.end()) {
                structs.push_back(bytes);
            } else {
                addFeatures(same->data(), bytes);
            }
        }
    }
}

void RequestedFeatures::apply(VkPhysicalDeviceFeatures2& enabled) {
    auto* tail = reinterpret_cast<VkBaseOutStructure*>(&enabled);
    for (std::vector<std::byte>& bytes : structs) {
        const VkStructureType type = getType(bytes);
        VkBaseOutStructure* found = nullptr;
        for (auto* link = reinterpret_cast<VkBaseOutStructure*>(&enabled); link != nullptr; link = link->pNext) {
            tail = link;
            if (link->sType == type) {
                found = link;
            }
        }

        if (found != nullptr) {
            addFeatures(found, bytes);
            continue;
        }

        auto* added = reinterpret_cast<VkBaseOutStructure*>(bytes.data());
        added->pNext = nullptr;
        tail->pNext = added;
    }
}

bool RequestedFeatures::isFeatureStruct(const std::vector<std::byte>& bytes) noexcept {
    return bytes.size() > kHeader && (bytes.size() - kHeader) % sizeof(VkBool32) == 0;
}

// The GPU fills a copy of the struct without its features, alone in the chain of the query, with the features it offers.
bool RequestedFeatures::isOffered(VkPhysicalDevice physicalDevice, const std::vector<std::byte>& bytes) {
    std::vector<std::byte> offered(bytes.size(), std::byte{0});
    std::memcpy(offered.data(), bytes.data(), sizeof(VkStructureType));
    VkPhysicalDeviceFeatures2 query{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = nullptr, .features = {}};
    if (getType(bytes) == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2) {
        vkGetPhysicalDeviceFeatures2(physicalDevice, &query);
        std::memcpy(offered.data() + kHeader, &query.features, std::min(sizeof(query.features), offered.size() - kHeader));
    } else {
        query.pNext = offered.data();
        vkGetPhysicalDeviceFeatures2(physicalDevice, &query);
    }

    for (std::size_t offset = kHeader; offset < bytes.size(); offset += sizeof(VkBool32)) {
        VkBool32 asked = VK_FALSE;
        VkBool32 given = VK_FALSE;
        std::memcpy(&asked, bytes.data() + offset, sizeof(VkBool32));
        std::memcpy(&given, offered.data() + offset, sizeof(VkBool32));
        if (asked == VK_TRUE && given != VK_TRUE) {
            return false;
        }
    }

    return true;
}

void RequestedFeatures::addFeatures(void* target, const std::vector<std::byte>& source) noexcept {
    auto* bytes = static_cast<std::byte*>(target);
    for (std::size_t offset = kHeader; offset < source.size(); offset += sizeof(VkBool32)) {
        VkBool32 asked = VK_FALSE;
        std::memcpy(&asked, source.data() + offset, sizeof(VkBool32));
        if (asked == VK_TRUE) {
            std::memcpy(bytes + offset, &asked, sizeof(VkBool32));
        }
    }
}

VkStructureType RequestedFeatures::getType(const std::vector<std::byte>& bytes) noexcept {
    VkStructureType type{};
    std::memcpy(&type, bytes.data(), sizeof(VkStructureType));
    return type;
}

} // namespace haylen::gpu::vulkan
