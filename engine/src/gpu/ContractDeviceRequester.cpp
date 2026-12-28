#include "gpu/ContractDeviceRequester.hpp"

#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu {

ContractDeviceRequester::~ContractDeviceRequester() {
    client.release();
}

std::optional<DeviceRequest> ContractDeviceRequester::request(Api api) {
    return ask(client, api, owner);
}

std::optional<DeviceRequest> ContractDeviceRequester::ask(DeviceRequesterClient requester, Api api, std::string owner) {
    DeviceRequest request{.owner = std::move(owner)};
    const DeviceRequesterClient::Request asked = requester.request(api, HaylenSink{.write = &ContractDeviceRequester::collect, .user = &request});
    if (!asked.asks) {
        return std::nullopt;
    }

    request.required = asked.required;
    request.oldest = {.major = static_cast<int>(asked.oldestMajor), .minor = static_cast<int>(asked.oldestMinor)};
    if (asked.adapter != 0) {
        request.adapter = asked.adapter;
    }

    if (asked.makesVulkanObjects) {
        addVulkanCalls(requester, getVulkan(request));
    }

    return request;
}

void ContractDeviceRequester::answer(Api api, Outcome outcome, const std::string& reason) {
    client.answer(api, outcome, reason);
}

// The calls hold the client by value, so they reach the plugin while a device starts with the request, which the requester outlives.
void ContractDeviceRequester::addVulkanCalls(DeviceRequesterClient requester, DeviceRequest::Vulkan& vulkan) {
    // clang-format off
    vulkan.createInstance = [requester](const void* info, DeviceRequest::Vulkan::Function getInstanceProcAddress, void** instance) {
        const DeviceRequesterClient::Made made = requester.createVulkanInstance({.info = reinterpret_cast<std::uintptr_t>(info), .getInstanceProcAddress = reinterpret_cast<std::uintptr_t>(getInstanceProcAddress)});
        *instance = reinterpret_cast<void*>(static_cast<std::uintptr_t>(made.handle));
        return made.vkResult;
    };
    vulkan.getPhysicalDevice = [requester](void* instance) {
        return reinterpret_cast<void*>(static_cast<std::uintptr_t>(requester.getVulkanPhysicalDevice(reinterpret_cast<std::uintptr_t>(instance))));
    };
    vulkan.createDevice = [requester](void* physicalDevice, const void* info, DeviceRequest::Vulkan::Function getInstanceProcAddress, void** device) {
        const DeviceRequesterClient::Made made = requester.createVulkanDevice({.physicalDevice = reinterpret_cast<std::uintptr_t>(physicalDevice), .info = reinterpret_cast<std::uintptr_t>(info), .getInstanceProcAddress = reinterpret_cast<std::uintptr_t>(getInstanceProcAddress)});
        *device = reinterpret_cast<void*>(static_cast<std::uintptr_t>(made.handle));
        return made.vkResult;
    };
    // clang-format on
}

DeviceRequest::Vulkan& ContractDeviceRequester::getVulkan(DeviceRequest& request) {
    if (!request.vulkan) {
        request.vulkan = DeviceRequest::Vulkan();
    }

    return *request.vulkan;
}

void ContractDeviceRequester::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const DeviceRequesterClient::Item written = core::ContractStruct::read<DeviceRequesterClient::Item>(item);
        DeviceRequest& request = *static_cast<DeviceRequest*>(user);
        const std::string name(written.name);
        switch (written.kind) {
        case DeviceRequesterClient::ItemKind::Library:
            request.libraries.push_back(name);
            return;
        case DeviceRequesterClient::ItemKind::VulkanInstanceExtension:
            getVulkan(request).instanceExtensions.push_back(name);
            return;
        case DeviceRequesterClient::ItemKind::VulkanDeviceExtension:
            getVulkan(request).deviceExtensions.push_back(name);
            return;
        case DeviceRequesterClient::ItemKind::VulkanLayer:
            getVulkan(request).layers.push_back(name);
            return;
        case DeviceRequesterClient::ItemKind::VulkanFeatures:
            getVulkan(request).features.emplace_back(written.data.begin(), written.data.end());
            return;
        case DeviceRequesterClient::ItemKind::WebGpuFeature:
            request.webGpuFeatures.push_back(written.value);
            return;
        }

        throw std::runtime_error(std::format("{} wrote an item of a kind that a request of the GPU device does not hold.", request.owner));
    });
    // clang-format on
}

} // namespace haylen::gpu
