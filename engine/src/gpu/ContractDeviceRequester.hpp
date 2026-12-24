#pragma once

#include <optional>
#include <string>

#include "haylen/gpu/DeviceRequesterClient.hpp"
#include "haylen/gpu/DeviceRequests.hpp"

namespace haylen::gpu {

// A requester of the GPU device that a plugin of any language gives through `haylen.gpu.DeviceRequester`, which turns its request into a `DeviceRequest` with the calls that reach the plugin when it makes the objects of Vulkan. It releases the requester of the plugin as it ends.
class ContractDeviceRequester final : public DeviceRequests::Requester {
  public:
    ContractDeviceRequester(DeviceRequesterClient requester, std::string name) noexcept : client(requester), owner(std::move(name)) {}
    ~ContractDeviceRequester() override;
    ContractDeviceRequester(const ContractDeviceRequester&) = delete;
    ContractDeviceRequester& operator=(const ContractDeviceRequester&) = delete;

    // Asks a requester of a plugin, which stays with the plugin and lasts as long as the device that starts with its request. The name is the owner that the sentences of the errors give.
    [[nodiscard]] static std::optional<DeviceRequest> ask(DeviceRequesterClient requester, Api api, std::string owner);

    [[nodiscard]] std::optional<DeviceRequest> request(Api api) override;
    void answer(Api api, Outcome outcome, const std::string& reason) override;

  private:
    // Takes each item that the requester writes into the sink of a request.
    static void collect(void* user, const void* item);

    // The part of a request that Vulkan reads, which the first item or call of Vulkan adds.
    [[nodiscard]] static DeviceRequest::Vulkan& getVulkan(DeviceRequest& request);

    // Gives the request the calls of the requester that make the objects of Vulkan.
    static void addVulkanCalls(DeviceRequesterClient requester, DeviceRequest::Vulkan& vulkan);

    DeviceRequesterClient client;
    std::string owner;
};

} // namespace haylen::gpu
