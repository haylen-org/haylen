#pragma once

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceFactoryClient.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/DevicesProvider.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::gpu {

// The provider of `haylen.gpu.Devices`, which the process provides, so its plugins add the devices of a graphics API or wrap them before the platform starts one. A factory leaves once it is removed or its owner ends, and every factory leaves with the service, while the devices that it made go on.
class DevicesService final : public DevicesProvider {
  public:
    explicit DevicesService(const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(Api api, DeviceFactoryClient factory, HaylenOwner owner) override;
    void remove(HaylenHandle factory) override;
    void listApis(HaylenSink apis) override;
    [[nodiscard]] bool prepareUnder(HaylenHandle factory, const DeviceFactoryClient::Options& options) override;
    [[nodiscard]] GraphicsDeviceClient createUnder(HaylenHandle factory, const GraphicsDeviceClient::Surface& surface, const DeviceFactoryClient::Options& options) override;

  private:
    struct Entry {
        Api api = Api::None;
        const Devices::Provider* provider = nullptr;
    };

    // The factory of the handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that left.
    [[nodiscard]] const Entry& get(HaylenHandle factory) const;

    const core::LifetimesService& lifetimes;
    core::OwnedEntries<Entry> entries;
};

} // namespace haylen::gpu
