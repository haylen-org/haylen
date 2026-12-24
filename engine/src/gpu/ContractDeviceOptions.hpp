#pragma once

#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceFactoryClient.hpp"
#include "haylen/gpu/DeviceOptions.hpp"

namespace haylen::gpu {

// Reads how a device starts from the options that a factory of a plugin hands to the factory under it.
class ContractDeviceOptions final {
  public:
    // The options with every request of their requesters for the API. Throws `core::ContractError` for an adapter that the contract does not name.
    [[nodiscard]] static DeviceOptions read(const DeviceFactoryClient::Options& options, Api api);

  private:
    // Adds what a requester asks, which is the request of the platform itself for a requester that the platform lent.
    static void addRequest(DeviceOptions& options, const DeviceFactoryClient::NamedRequester& requester, Api api);
};

} // namespace haylen::gpu
