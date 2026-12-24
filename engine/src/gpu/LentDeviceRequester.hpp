#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/gpu/DeviceRequest.hpp"
#include "haylen/gpu/DeviceRequesterClient.hpp"
#include "haylen/gpu/DeviceRequesterProvider.hpp"

namespace haylen::gpu {

// A request that the platform gathered, such as the one of the XR runtime of the system, lent through `haylen.gpu.DeviceRequester` to a factory of a plugin, whose device asks it and answers it. It lasts for the call that hands it over.
class LentDeviceRequester final : public DeviceRequesterProvider {
  public:
    explicit LentDeviceRequester(std::shared_ptr<const DeviceRequest> lent) noexcept;

    // The request behind a lent requester, or null for a requester of another implementation.
    [[nodiscard]] static std::shared_ptr<const DeviceRequest> find(DeviceRequesterClient requester) noexcept;

    [[nodiscard]] DeviceRequesterClient::Request request(Api api, HaylenSink items) override;
    void answer(Api api, DeviceRequesterClient::Outcome outcome, std::string_view reason) override;
    [[nodiscard]] DeviceRequesterClient::Made createVulkanInstance(const DeviceRequesterClient::VulkanInstanceOptions& options) override;
    [[nodiscard]] std::uint64_t getVulkanPhysicalDevice(std::uint64_t instance) override;
    [[nodiscard]] DeviceRequesterClient::Made createVulkanDevice(const DeviceRequesterClient::VulkanDeviceOptions& options) override;
    void release() noexcept override;

  private:
    static void write(HaylenSink items, const DeviceRequesterClient::Item& item);

    // The calls of an owner that makes the objects of Vulkan itself. Throws `core::ContractError` for a request without them.
    [[nodiscard]] const DeviceRequest::Vulkan& getMaker() const;

    std::shared_ptr<const DeviceRequest> asked;
};

} // namespace haylen::gpu
