#pragma once

#include <memory>

#include "gpu/ContractSurface.hpp"
#include "gpu/DeviceOwner.hpp"
#include "gpu/LentDevice.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"

namespace haylen::gpu {

// The device under the one of a plugin, which `haylen.gpu.Devices` made for the plugin that wraps it. It belongs to that plugin, which releases it once.
class UnderDevice final : public LentDevice {
  public:
    // Lends the device with the surface of the window that it was made on, or none for a device that draws offscreen.
    [[nodiscard]] static GraphicsDeviceClient lend(std::unique_ptr<Device> device, std::unique_ptr<ContractSurface> window);

    void release() noexcept override;

  protected:
    [[nodiscard]] Device& getDevice() const noexcept override;

  private:
    UnderDevice(std::unique_ptr<Device> lent, std::unique_ptr<ContractSurface> window);

    // It ends before the surfaces that it draws into.
    DeviceOwner device;
};

} // namespace haylen::gpu
