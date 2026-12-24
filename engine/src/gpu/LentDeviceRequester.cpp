#include "gpu/LentDeviceRequester.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::gpu {

LentDeviceRequester::LentDeviceRequester(std::shared_ptr<const DeviceRequest> lent) noexcept : asked(std::move(lent)) {}

std::shared_ptr<const DeviceRequest> LentDeviceRequester::find(DeviceRequesterClient requester) noexcept {
    const auto* const lent = dynamic_cast<const LentDeviceRequester*>(DeviceRequesterProvider::findProvider(requester.getObject()));
    return lent != nullptr ? lent->asked : nullptr;
}

DeviceRequesterClient::Request LentDeviceRequester::request(Api, HaylenSink items) {
    using Kind = DeviceRequesterClient::ItemKind;
    for (const std::string& library : asked->libraries) {
        write(items, {.kind = Kind::Library, .name = library});
    }

    for (const std::uint32_t feature : asked->webGpuFeatures) {
        write(items, {.kind = Kind::WebGpuFeature, .value = feature});
    }

    if (asked->vulkan) {
        for (const std::string& extension : asked->vulkan->instanceExtensions) {
            write(items, {.kind = Kind::VulkanInstanceExtension, .name = extension});
        }

        for (const std::string& extension : asked->vulkan->deviceExtensions) {
            write(items, {.kind = Kind::VulkanDeviceExtension, .name = extension});
        }

        for (const std::string& layer : asked->vulkan->layers) {
            write(items, {.kind = Kind::VulkanLayer, .name = layer});
        }

        for (const std::vector<std::byte>& features : asked->vulkan->features) {
            write(items, {.kind = Kind::VulkanFeatures, .data = features});
        }
    }

    return {
        .asks = true,
        .required = asked->required,
        .oldestMajor = static_cast<std::uint32_t>(asked->oldest.major),
        .oldestMinor = static_cast<std::uint32_t>(asked->oldest.minor),
        .adapter = asked->adapter.value_or(0),
        .makesVulkanObjects = asked->vulkan && asked->vulkan->makesObjects(),
    };
}

// The platform itself tells the owner how the device started, so only a device that leaves the request out has something to tell here.
void LentDeviceRequester::answer(Api, DeviceRequesterClient::Outcome outcome, std::string_view reason) {
    if (outcome == DeviceRequesterClient::Outcome::Declined && asked->onDeclined) {
        asked->onDeclined(std::string(reason));
    }
}

DeviceRequesterClient::Made LentDeviceRequester::createVulkanInstance(const DeviceRequesterClient::VulkanInstanceOptions& options) {
    void* instance = nullptr;
    const auto* const info = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(options.info));
    const auto getInstanceProcAddress = reinterpret_cast<DeviceRequest::Vulkan::Function>(static_cast<std::uintptr_t>(options.getInstanceProcAddress));
    const std::int32_t result = getMaker().createInstance(info, getInstanceProcAddress, &instance);
    return {.vkResult = result, .handle = reinterpret_cast<std::uintptr_t>(instance)};
}

std::uint64_t LentDeviceRequester::getVulkanPhysicalDevice(std::uint64_t instance) {
    return reinterpret_cast<std::uintptr_t>(getMaker().getPhysicalDevice(reinterpret_cast<void*>(static_cast<std::uintptr_t>(instance))));
}

DeviceRequesterClient::Made LentDeviceRequester::createVulkanDevice(const DeviceRequesterClient::VulkanDeviceOptions& options) {
    void* device = nullptr;
    auto* const physicalDevice = reinterpret_cast<void*>(static_cast<std::uintptr_t>(options.physicalDevice));
    const auto* const info = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(options.info));
    const auto getInstanceProcAddress = reinterpret_cast<DeviceRequest::Vulkan::Function>(static_cast<std::uintptr_t>(options.getInstanceProcAddress));
    const std::int32_t result = getMaker().createDevice(physicalDevice, info, getInstanceProcAddress, &device);
    return {.vkResult = result, .handle = reinterpret_cast<std::uintptr_t>(device)};
}

// The platform keeps the request, so nothing ends with the object that lends it.
void LentDeviceRequester::release() noexcept {}

void LentDeviceRequester::write(HaylenSink items, const DeviceRequesterClient::Item& item) {
    const HaylenGpuDeviceRequesterItem written = DeviceRequesterClient::Item::toC(item);
    items.write(items.user, &written);
}

const DeviceRequest::Vulkan& LentDeviceRequester::getMaker() const {
    if (!asked->vulkan || !asked->vulkan->createInstance || !asked->vulkan->getPhysicalDevice || !asked->vulkan->createDevice) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, asked->owner + " makes no objects of Vulkan itself.");
    }

    return *asked->vulkan;
}

} // namespace haylen::gpu
