#pragma once

#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/gpu/DeviceRequesterClient.hpp"
#include "haylen/gpu/DeviceRequests.hpp"
#include "haylen/gpu/DeviceRequestsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::gpu {

// The provider of `haylen.gpu.DeviceRequests`, which the kernel of the process provides, so the plugins of the process ask for what they need of the GPU device before the platform starts it. A requester leaves once it is removed or its owner ends, and every requester leaves with the service.
class DeviceRequestsService final : public DeviceRequestsProvider {
  public:
    explicit DeviceRequestsService(const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(DeviceRequesterClient requester, std::string_view name, HaylenOwner owner) override;
    void remove(HaylenHandle requester) override;

  private:
    const core::LifetimesService& lifetimes;
    core::OwnedEntries<std::shared_ptr<DeviceRequests::Requester>> entries;
};

} // namespace haylen::gpu
