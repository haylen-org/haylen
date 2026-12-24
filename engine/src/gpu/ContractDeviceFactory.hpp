#pragma once

#include <memory>
#include <optional>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceFactoryClient.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu {

// The factory of the devices of a graphics API that a plugin of any language adds through `haylen.gpu.Devices`, which the platform asks as it asks the devices of the build. It releases the factory of the plugin as it ends.
class ContractDeviceFactory final : public Devices::Provider {
  public:
    explicit ContractDeviceFactory(DeviceFactoryClient factory) noexcept : client(factory) {}
    ~ContractDeviceFactory() override;
    ContractDeviceFactory(const ContractDeviceFactory&) = delete;
    ContractDeviceFactory& operator=(const ContractDeviceFactory&) = delete;

    [[nodiscard]] bool prepare(const DeviceOptions& options) override;
    [[nodiscard]] std::unique_ptr<Device> create(const std::optional<Surface>& surface, const DeviceOptions& options) override;

  private:
    DeviceFactoryClient client;
};

} // namespace haylen::gpu
